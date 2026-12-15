#pragma once
#include "PathNodes.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace aura {
struct TrafficAgent {
    std::array<double,3> position{};
    std::size_t node = 0;
    float speed = 0;
    float heading = 0;
    bool vehicle = true;
};

// Deterministic, bounded population motion over the openSA path-node data.
// Link topology is optional in older node files, so agents advance to the
// nearest node and wrap through the bounded node set.
class TrafficSimulation {
public:
    enum class Authority { ambient, server_managed, disabled };
    explicit TrafficSimulation(const PathData* paths = nullptr) : paths_(paths) {}
    void set_paths(const PathData* paths) { paths_ = paths; agents_.clear(); }
    void set_authority(Authority authority) { authority_ = authority; if (authority_ != Authority::ambient) agents_.clear(); }
    Authority authority() const { return authority_; }
    bool spawn(std::array<double,3> near, bool vehicle, float speed) {
        if (authority_ != Authority::ambient || !paths_ || !std::isfinite(speed) || speed < 0 || speed > 30 || agents_.size() >= 256) return false;
        const auto node = nearest(near, vehicle);
        if (!node) return false;
        agents_.push_back({{paths_->areas[0].nodes[*node].x, paths_->areas[0].nodes[*node].y,
                             paths_->areas[0].nodes[*node].z}, *node, speed, 0, vehicle});
        return true;
    }
    void update(double seconds) {
        if (authority_ != Authority::ambient || !std::isfinite(seconds) || seconds < 0 || seconds > .25 || !paths_) return;
        auto& nodes = paths_->areas[0].nodes;
        if (nodes.empty()) return;
        for (auto& agent : agents_) {
            const auto& target = nodes[agent.node];
            const auto dx = double(target.x) - agent.position[0], dy = double(target.y) - agent.position[1];
            const auto distance = std::hypot(dx,dy);
            if (distance < .05) { agent.node = (agent.node + 1) % nodes.size(); continue; }
            agent.heading = static_cast<float>(std::atan2(dy, dx));
            const auto step = std::min(distance, double(agent.speed) * seconds);
            agent.position[0] += dx / distance * step;
            agent.position[1] += dy / distance * step;
            agent.position[2] += (double(target.z) - agent.position[2]) * std::min(1.0, seconds * 4.0);
        }
    }
    const std::vector<TrafficAgent>& agents() const { return agents_; }
private:
    std::optional<std::size_t> nearest(std::array<double,3> near, bool vehicle) const {
        const auto& nodes = paths_->areas[0].nodes;
        std::optional<std::size_t> found; double best = 1e30;
        for (std::size_t i=0;i<nodes.size();++i) if (nodes[i].vehicle == vehicle) {
            const auto d=std::hypot(double(nodes[i].x)-near[0],double(nodes[i].y)-near[1]);
            if (d<best) { best=d; found=i; }
        }
        return found;
    }
    const PathData* paths_ = nullptr;
    std::vector<TrafficAgent> agents_;
    Authority authority_ = Authority::ambient;
};
}
