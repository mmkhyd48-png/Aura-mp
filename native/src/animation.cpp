#include "aura/animation.hpp"
#include "IfpAnim.h"

#include <algorithm>
#include <cmath>
#include <numeric>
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
            if (entry.time < 0 || (!track.empty() && entry.time < track.back().time)) {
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
}
