#pragma once
#include "aura/renderware.hpp"
#include <string_view>

namespace aura {
struct BonePose {
    int bone;
    std::array<double, 4> rotation;
    std::array<double, 3> translation;
    bool has_translation;
};

// Returns posed copies of bind frames. Geometry skin weights are separate.
std::vector<rw::Frame> pose_frames(const std::vector<rw::Frame>& bind, const std::vector<BonePose>& pose);

class AnimationClip {
public:
    struct Key { double time; BonePose pose; };
    static AnimationClip from_ifp(const std::vector<std::uint8_t>& bytes, std::string_view name);
    std::vector<BonePose> sample(double seconds, bool loop) const;
    double duration() const { return duration_; }
private:
    std::vector<std::vector<Key>> tracks_;
    double duration_ = 0;
};
}
