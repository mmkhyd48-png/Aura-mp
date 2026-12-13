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
    rw::Mesh sample_state(Locomotion state,double seconds) const {
        if(!std::isfinite(seconds)||seconds<0)throw std::runtime_error("Invalid animation time");
        const auto found=clips_.find(state);
        if(found==clips_.end())return sample(seconds,state!=Locomotion::airborne);
        const auto posed=pose_frames(bind_,found->second.sample(seconds,state!=Locomotion::airborne));
        return deform_skin(mesh_,skin_,skin_palette(skin_,posed));
    }
    double duration() const {return clip_.duration();}
private:
    rw::Mesh mesh_;
    std::vector<rw::Frame> bind_;
    SkinBinding skin_;
    AnimationClip clip_;
    std::map<Locomotion,AnimationClip> clips_;
};
}
