#pragma once
#include "aura/animation.hpp"
#include "aura/skinning.hpp"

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
    double duration() const {return clip_.duration();}
private:
    rw::Mesh mesh_;
    std::vector<rw::Frame> bind_;
    SkinBinding skin_;
    AnimationClip clip_;
};
}
