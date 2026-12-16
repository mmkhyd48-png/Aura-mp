#include "aura/animation.hpp"
#include "IfpAnim.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <map>
#include <set>
#include <stdexcept>

namespace aura {
namespace {
void normalize(std::array<double, 4>& q) {
    const auto length = std::sqrt(std::inner_product(q.begin(), q.end(), q.begin(), 0.0));
    if (length <= 1e-12 || !std::isfinite(length)) throw std::runtime_error("Invalid bone quaternion");
    for (auto& component : q) component /= length;
}
}
AnimationClip AnimationClip::from_ifp(const std::vector<std::uint8_t>& bytes, std::string_view name) {
    if (bytes.size() > 16 * 1024 * 1024) throw std::runtime_error("IFP exceeds import limit");
    auto label = std::string(name);
    for (auto& c : label) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    std::unordered_map<std::string, sa::IfpAnim> bank;
    if (!sa::ParseIfp(bytes, bank)) throw std::runtime_error("Malformed or unsupported ANP3 animation bank");
    const auto found = bank.find(label);
    if (found == bank.end()) throw std::runtime_error("Animation is absent from IFP");
    AnimationClip clip;
    std::set<int> bones;
    for (const auto& sequence : found->second.seqs) {
        if (sequence.keys.empty()) continue;
        if (!bones.insert(sequence.boneTag).second) throw std::runtime_error("Duplicate animation bone");
        auto& track = clip.tracks_.emplace_back();
        for (const auto& entry : sequence.keys) {
            if (entry.time < 0 || (!track.empty() && entry.time <= track.back().time)) {
                throw std::runtime_error("Invalid animation key order");
            }
            Key key{entry.time, {sequence.boneTag, {}, {}, sequence.hasTrans}};
            std::copy_n(entry.q, 4, key.pose.rotation.begin());
            normalize(key.pose.rotation);
            if (sequence.hasTrans) std::copy_n(entry.t, 3, key.pose.translation.begin());
            track.push_back(key);
        }
        clip.duration_ = std::max(clip.duration_, track.back().time);
    }
    if (clip.tracks_.empty()) throw std::runtime_error("Animation has no bone tracks");
    return clip;
}

std::vector<BonePose> AnimationClip::sample(double seconds, bool loop) const {
    if (!std::isfinite(seconds) || seconds < 0) throw std::runtime_error("Invalid animation sample time");
    const auto time = loop && duration_ > 0 ? std::fmod(seconds, duration_) : std::min(seconds, duration_);
    std::vector<BonePose> pose;
    pose.reserve(tracks_.size());
    for (const auto& track : tracks_) {
        const auto next = std::upper_bound(track.begin(), track.end(), time,
            [](double t, const Key& key) { return t < key.time; });
        if (next == track.begin()) { pose.push_back(next->pose); continue; }
        const auto& a = *(next - 1);
        auto result = a.pose;
        if (next != track.end()) {
            const auto& b = *next;
            const auto blend = (time - a.time) / (b.time - a.time);
            const auto dot = std::inner_product(a.pose.rotation.begin(), a.pose.rotation.end(),
                                               b.pose.rotation.begin(), 0.0);
            for (unsigned i = 0; i < 4; ++i) {
                result.rotation[i] = (1-blend)*a.pose.rotation[i] +
                    (dot < 0 ? -blend : blend)*b.pose.rotation[i];
            }
            normalize(result.rotation);
            for (unsigned i = 0; i < 3; ++i) {
                result.translation[i] += blend * (b.pose.translation[i] - a.pose.translation[i]);
            }
        }
        pose.push_back(result);
    }
    return pose;
}
std::vector<rw::Frame> pose_frames(const std::vector<rw::Frame>& bind, const std::vector<BonePose>& pose) {
    std::map<int, const BonePose*> by_bone;
    for (const auto& bone : pose) {
        if (!by_bone.emplace(bone.bone, &bone).second) throw std::runtime_error("Duplicate bone pose");
    }
    auto frames = bind;
    for (auto& frame : frames) {
        if (frame.bone < 0) continue;
        const auto found = by_bone.find(frame.bone);
        if (found == by_bone.end()) continue;
        const auto& sample = *found->second;
        auto q = sample.rotation;
        normalize(q);
        const auto [x,y,z,w] = q;
        frame.local[0] = {1-2*(y*y+z*z), 2*(x*y+z*w), 2*(x*z-y*w)};
        frame.local[1] = {2*(x*y-z*w), 1-2*(x*x+z*z), 2*(y*z+x*w)};
        frame.local[2] = {2*(x*z+y*w), 2*(y*z-x*w), 1-2*(x*x+y*y)};
        if (sample.has_translation) {
            if (!std::all_of(sample.translation.begin(), sample.translation.end(),
                [](double v) { return std::isfinite(v); })) throw std::runtime_error("Invalid bone translation");
            frame.local[3] = sample.translation;
        }
    }
    rw::resolve_frame_worlds(frames);
    return frames;
}

}
