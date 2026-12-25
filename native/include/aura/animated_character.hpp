#pragma once
#include "aura/animation.hpp"
#include "aura/skinning.hpp"
#include "aura/gameplay.hpp"
#include <map>
#include <numeric>
#include <istream>

namespace aura {
// One skinned mesh with an explicitly supplied bone binding.
// DFF skin plugin decoding and character placement are separate.
class AnimatedCharacter {
public:
    enum class Action { entering, seated, exiting, driver, passenger };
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
        return grounded_mesh(clip_.sample(seconds,loop));
    }
    // Opt-in for original clips with root translation driven separately by
    // gameplay physics. Retain vertical movement and ground at idle rest.
    void ground_on_foot_root(int bone) {
        const auto idle=clip_.sample(0,true);
        const auto it=std::find_if(idle.begin(),idle.end(),[bone](const BonePose& p){return p.bone==bone&&p.has_translation;});
        if (it==idle.end() || std::none_of(bind_.begin(),bind_.end(),[bone](const rw::Frame& f){return f.bone==bone;}))
            throw std::runtime_error("Missing animation root translation");
        root_bone_=bone; root_anchor_=it->translation; ground_offset_=0;
        auto standing=grounded_mesh(idle);
        if(standing.vertices.empty())throw std::runtime_error("Missing character vertices");
        ground_offset_=-double(standing.vertices.front().position[2]);
        for(const auto& v:standing.vertices) ground_offset_=std::max(ground_offset_, -double(v.position[2]));
    }
    void set_clip(Locomotion state,AnimationClip clip) {
        const auto posed=pose_frames(bind_,clip.sample(0,true));
        (void)deform_skin(mesh_,skin_,skin_palette(skin_,posed));
        clips_.insert_or_assign(state,std::move(clip));
    }
    void set_action_clip(Action action, AnimationClip clip) {
        const auto posed=pose_frames(bind_,clip.sample(0,false));
        (void)deform_skin(mesh_,skin_,skin_palette(skin_,posed));
        action_clips_.insert_or_assign(action, std::move(clip));
    }
    void load_actions(std::istream& mappings,const std::vector<std::uint8_t>& bank) {
        const std::map<std::string,Action> roles{{"driver",Action::driver},{"passenger",Action::passenger},
            {"seated",Action::seated},{"enter",Action::entering},{"exit",Action::exiting}};
        char row[160];
        for (int i=0;i<5 && mappings.getline(row,sizeof(row));++i) {
            std::string line(row);
            if (!line.empty() && line.back()=='\r') line.pop_back();
            auto eq=line.find('=');
            auto role=roles.find(line.substr(0,eq));
            if (eq==line.npos || role==roles.end()) continue;
            try { set_action_clip(role->second,AnimationClip::from_ifp(bank,line.substr(eq+1))); }
            catch (const std::runtime_error&) { /* Optional clip absent or incompatible. */ }
        }
    }
    bool has_seated_action(bool driver) const noexcept {
        return action_clips_.count(driver?Action::driver:Action::passenger)!=0||
               action_clips_.count(Action::seated)!=0;
    }
    rw::Mesh sample_action(Action action, double seconds) const {
        auto found=action_clips_.find(action);
        const bool loop=action==Action::driver || action==Action::passenger || action==Action::seated;
        if(loop && found==action_clips_.end()) found=action_clips_.find(Action::seated);
        if(found==action_clips_.end()) return sample_state(Locomotion::idle, seconds);
        const auto posed=pose_frames(bind_, found->second.sample(seconds, loop));
        return deform_skin(mesh_, skin_, skin_palette(skin_, posed));
    }
    rw::Mesh vehicle_pose(bool driver, bool entering, double time, rw::Mesh walking) const {
        auto seat=sample_action(driver ? Action::driver : Action::passenger,time);
        const double t=std::clamp(time/0.25,0.0,1.0);
        const auto action=entering ? Action::entering : Action::exiting;
        auto clip=action_clips_.find(action);
        if (clip==action_clips_.end()) return blend(walking,std::move(seat),entering?t:1-t);
        auto mid=sample_action(action,t*clip->second.duration());
        if(t<0.5) return blend(entering?walking:seat,std::move(mid),2*t);
        return blend(mid,entering?std::move(seat):std::move(walking),2*t-1);
    }
    rw::Mesh sample_state(Locomotion state,double seconds) const {
        if(!std::isfinite(seconds)||seconds<0)throw std::runtime_error("Invalid animation time");
        const auto found=clips_.find(state);
        if(found==clips_.end())return sample(seconds,state!=Locomotion::airborne);
        return grounded_mesh(found->second.sample(seconds,state!=Locomotion::airborne));
    }
    // Blend IFP poses before skinning, avoiding vertex-space popping at
    // locomotion boundaries. Missing bones retain the destination pose.
    rw::Mesh sample_blended(Locomotion from, Locomotion to, double seconds, double alpha) const {
        if (!std::isfinite(alpha) || alpha < 0 || alpha > 1) throw std::runtime_error("Invalid pose blend");
        const auto a = pose_for(from, seconds), b = pose_for(to, seconds);
        auto mixed = b;
        for (auto& dst : mixed) {
            const auto it = std::find_if(a.begin(), a.end(), [&](const BonePose& p){ return p.bone == dst.bone; });
            if (it == a.end()) continue;
            auto source = it->rotation;
            const auto dot = std::inner_product(source.begin(), source.end(), dst.rotation.begin(), 0.0);
            if (dot < 0) for (auto& q : source) q = -q;
            for (unsigned k=0;k<4;++k) dst.rotation[k] = (1-alpha)*source[k] + alpha*dst.rotation[k];
            const auto len=std::sqrt(std::inner_product(dst.rotation.begin(),dst.rotation.end(),dst.rotation.begin(),0.0));
            if (len > 1e-9) for (auto& q:dst.rotation) q/=len;
            if (dst.has_translation && it->has_translation)
                for (unsigned k=0;k<3;++k) dst.translation[k]=(1-alpha)*it->translation[k]+alpha*dst.translation[k];
        }
        return grounded_mesh(std::move(mixed));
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
    rw::Mesh grounded_mesh(std::vector<BonePose> pose) const {
        if(root_bone_>=0)for(auto& p:pose)if(p.bone==root_bone_&&p.has_translation) {
            p.translation[0]=root_anchor_[0]; p.translation[1]=root_anchor_[1];
        }
        auto result=deform_skin(mesh_,skin_,skin_palette(skin_,pose_frames(bind_,pose)));
        if(root_bone_>=0)for(auto& v:result.vertices)v.position[2]+=static_cast<float>(ground_offset_);
        return result;
    }
    int root_bone_=-1;
    std::array<double,3> root_anchor_{};
    double ground_offset_=0;
    std::vector<BonePose> pose_for(Locomotion state, double seconds) const {
        const auto found=clips_.find(state);
        if(found==clips_.end()) return clip_.sample(seconds,state!=Locomotion::airborne);
        return found->second.sample(seconds,state!=Locomotion::airborne);
    }
    rw::Mesh mesh_;
    std::vector<rw::Frame> bind_;
    SkinBinding skin_;
    AnimationClip clip_;
    std::map<Locomotion,AnimationClip> clips_;
    std::map<Action,AnimationClip> action_clips_;
};
}
