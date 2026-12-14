#pragma once
#include "aura/animation.hpp"
#include "aura/skinning.hpp"
#include "aura/gameplay.hpp"
#include <map>

namespace aura {
// One skinned mesh with an explicitly supplied bone binding.
// DFF skin plugin decoding and character placement are separate.
class AnimatedCharacter {
public:
    enum class Action { entering, seated, exiting };
    AnimatedCharacter(rw::Mesh mesh, std::vector<rw::Frame> bind,
                      SkinBinding skin, AnimationClip clip)
        : mesh_(std::move(mesh)), bind_(std::move(bind)),
          skin_(std::move(skin)), clip_(std::move(clip)) {
        if(bind_.empty() || skin_.frames.empty())
            throw std::runtime_error("Missing character skeleton");
        (void)sample(0);
    }
    rw::Mesh sample(double seconds, bool loop=true) const {
        if(!std::isfinite(seconds) || seconds<0)
            throw std::runtime_error("Invalid animation time");
        const auto posed=pose_frames(bind_,clip_.sample(seconds,loop));
        return deform_skin(mesh_,skin_,skin_palette(skin_,posed));
    }
    void set_clip(Locomotion state,AnimationClip clip) {
        const auto posed=pose_frames(bind_,clip.sample(0,true));
        (void)deform_skin(mesh_,skin_,skin_palette(skin_,posed));
        clips_.insert_or_assign(state,std::move(clip));
    }
    void set_action_clip(Action action, AnimationClip clip) {
        (void)clip.sample(0, false);
        action_clips_.insert_or_assign(action, std::move(clip));
    }
    rw::Mesh sample_action(Action action, double seconds) const {
        const auto found=action_clips_.find(action);
        if(found==action_clips_.end()) return sample_state(Locomotion::idle, seconds);
        const auto posed=pose_frames(bind_, found->second.sample(seconds, false));
        return deform_skin(mesh_, skin_, skin_palette(skin_, posed));
    }
    rw::Mesh sample_state(Locomotion state,double seconds) const {
        if(!std::isfinite(seconds)||seconds<0)throw std::runtime_error("Invalid animation time");
        const auto found=clips_.find(state);
        if(found==clips_.end())return sample(seconds,state!=Locomotion::airborne);
        const auto posed=pose_frames(bind_,found->second.sample(seconds,state!=Locomotion::airborne));
        return deform_skin(mesh_,skin_,skin_palette(skin_,posed));
    }
    // Blend already deformed meshes with identical topology. This is a
    // lightweight CPU crossfade, not quaternion-space skeletal blending.
    static rw::Mesh blend(const rw::Mesh& from,rw::Mesh to,double alpha) {
        if(!std::isfinite(alpha)||from.vertices.size()!=to.vertices.size())
            throw std::runtime_error("Invalid character blend");
        alpha=std::clamp(alpha,0.0,1.0);
        for(std::size_t i=0;i<to.vertices.size();++i) {
            auto& v=to.vertices[i];
            for(unsigned k=0;k<3;++k) {
                v.position[k]=static_cast<float>((1-alpha)*from.vertices[i].position[k]+alpha*v.position[k]);
                v.normal[k]=static_cast<float>((1-alpha)*from.vertices[i].normal[k]+alpha*v.normal[k]);
            }
            const auto length=std::hypot(v.normal[0],v.normal[1],v.normal[2]);
            if(to.has_normals&&length>1e-8)
                for(auto& n:v.normal)n=static_cast<float>(n/length);
        }
        return to;
    }
    double duration() const {return clip_.duration();}
private:
    rw::Mesh mesh_;
    std::vector<rw::Frame> bind_;
    SkinBinding skin_;
    AnimationClip clip_;
    std::map<Locomotion,AnimationClip> clips_;
    std::map<Action,AnimationClip> action_clips_;
};
}
