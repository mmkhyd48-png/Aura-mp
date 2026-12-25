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
    std::uint16_t area=0;
    NodeAddr previous{0xffff,0xffff};
};

// Bounded local population following original path links across all 64
// regions. Server-owned actors are never added to this ambient population.
class TrafficSimulation {
public:
    enum class Authority { ambient, server_managed, disabled };
    explicit TrafficSimulation(const PathData* paths = nullptr) : paths_(paths) {}
    void set_paths(const PathData* paths) { paths_ = paths; agents_.clear(); }
    void set_authority(Authority authority) { authority_ = authority; if (authority_ != Authority::ambient) agents_.clear(); }
    Authority authority() const { return authority_; }
    bool spawn(std::array<double,3> near, bool vehicle, float speed) {
        if (authority_ != Authority::ambient || !paths_ || !std::isfinite(speed) || speed < 0 || speed > 30 || agents_.size() >= 256) return false;
        const auto address = nearest(near, vehicle);
        if (!address) return false;
        const auto& node=paths_->areas[address->area].nodes[address->node];
        agents_.push_back({{node.x,node.y,node.z},address->node,speed,0,vehicle,address->area});
        return true;
    }
    void prune(std::array<double,3> near,double radius=200) {
        agents_.erase(std::remove_if(agents_.begin(),agents_.end(),[&](const TrafficAgent& a) {
            return std::hypot(a.position[0]-near[0],a.position[1]-near[1])>radius;
        }),agents_.end());
    }
    void update(double seconds) {
        if (authority_ != Authority::ambient || !std::isfinite(seconds) || seconds < 0 || seconds > .25 || !paths_) return;
        for (auto& agent : agents_) {
            if(agent.area>=64||agent.node>=paths_->areas[agent.area].nodes.size())continue;
            const auto& target = paths_->areas[agent.area].nodes[agent.node];
            const auto dx = double(target.x) - agent.position[0], dy = double(target.y) - agent.position[1];
            const auto distance = std::hypot(dx,dy);
            if (distance < .05) {
                if(auto next=next_node(agent)){
                    agent.previous={agent.area,static_cast<std::uint16_t>(agent.node)};
                    agent.area=next->area;agent.node=next->node;
                }
                continue;
            }
            agent.heading = static_cast<float>(std::atan2(dy, dx));
            const auto step = std::min(distance, double(agent.speed) * seconds);
            agent.position[0] += dx / distance * step;
            agent.position[1] += dy / distance * step;
            agent.position[2] += (double(target.z) - agent.position[2]) * std::min(1.0, seconds * 4.0);
        }
    }
    const std::vector<TrafficAgent>& agents() const { return agents_; }
private:
    bool eligible(const PathNode& n,bool vehicle) const noexcept {
        return n.vehicle==vehicle&&!n.switchedOff&&!n.water;
    }
    std::optional<NodeAddr> nearest(std::array<double,3> near, bool vehicle) const {
        std::optional<NodeAddr> found; double best=80.0;
        for(std::uint16_t area=0;area<64;++area) {
            const auto& nodes=paths_->areas[area].nodes;
            for(std::size_t i=0;i<nodes.size()&&i<=0xfffe;++i) {
                const auto& n=nodes[i];if(!eligible(n,vehicle)||std::abs(double(n.z)-near[2])>12)continue;
                const auto d=std::hypot(double(n.x)-near[0],double(n.y)-near[1]);
                if(d>=best)continue;
                if(std::any_of(agents_.begin(),agents_.end(),[&](const TrafficAgent& a){return std::hypot(a.position[0]-n.x,a.position[1]-n.y)<5;}))continue;
                found=NodeAddr{area,static_cast<std::uint16_t>(i)};best=d;
            }
        }
        return found;
    }
    std::optional<NodeAddr> next_node(const TrafficAgent& a) const {
        const auto& area=paths_->areas[a.area];
        const auto& current=area.nodes[a.node];
        std::optional<NodeAddr> back;
        for(unsigned i=0;i<current.numLinks&&current.baseLinkId>=0;++i) {
            const auto index=static_cast<std::size_t>(current.baseLinkId)+i;
            if(index>=area.links.size())break;
            const auto addr=area.links[index];
            if(!addr.valid()||addr.area>=64||addr.node>=paths_->areas[addr.area].nodes.size()||
               (addr.area==a.area&&addr.node==a.node))continue;
            const auto& n=paths_->areas[addr.area].nodes[addr.node];
            if(!eligible(n,a.vehicle)||std::hypot(double(n.x)-current.x,double(n.y)-current.y)>100)continue;
            if(addr.area==a.previous.area&&addr.node==a.previous.node){back=addr;continue;}
            return addr;
        }
        if(back)return back;
        // Older synthetic or test node sets may omit link addresses. Use only
        // a reasonably close node of the same class in that region.
        if(current.numLinks==0) {
            double best=35;std::optional<NodeAddr> fallback;
            for(std::size_t i=0;i<area.nodes.size()&&i<=0xfffe;++i){
                const auto& n=area.nodes[i];if(i==a.node||!eligible(n,a.vehicle))continue;
                const auto d=std::hypot(double(n.x)-current.x,double(n.y)-current.y);
                if(d<best){best=d;fallback=NodeAddr{a.area,static_cast<std::uint16_t>(i)};}
            }
            return fallback;
        }
        return {};
    }
    const PathData* paths_ = nullptr;
    std::vector<TrafficAgent> agents_;
    Authority authority_ = Authority::ambient;
};
}
