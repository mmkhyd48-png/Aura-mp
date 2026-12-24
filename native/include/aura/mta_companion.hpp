#pragma once
#include "aura/gameplay_world.hpp"
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <set>
#include <vector>

namespace aura {

// Data for the separately authorized aura_world resource. It never
// represents a native MTA player or satisfies any MtaClientSession gate.
struct MtaCompanionActor {
    std::uint16_t id = 0;
    std::array<double, 3> position{};
    double yaw_degrees = 0;
    std::uint32_t model = 7;
};

struct MtaCompanionSnapshot {
    std::uint32_t sequence = 0;
    std::uint16_t local_id = 0, dimension = 65001;
    std::vector<MtaCompanionActor> actors;
};

class MtaCompanionGameplay {
public:
    explicit MtaCompanionGameplay(GameplayWorld& world) : world_(world) {}
    ~MtaCompanionGameplay() { clear(); }
    MtaCompanionGameplay(const MtaCompanionGameplay&) = delete;
    MtaCompanionGameplay& operator=(const MtaCompanionGameplay&) = delete;

    // Only the host's validated companion HTTP response may call accept().
    // Validate the complete roster before changing any world state.
    bool accept(const MtaCompanionSnapshot& snapshot) {
        if (snapshot.dimension != 65001 || snapshot.sequence > 2147483647u ||
            snapshot.local_id < 1 || snapshot.local_id > 16 ||
            snapshot.actors.empty() || snapshot.actors.size() > 16 ||
            (sequence_ && (snapshot.sequence <= *sequence_ || snapshot.local_id != local_id_)) ||
            (!sequence_ && snapshot.sequence != 0))
            return false;
        std::set<std::uint16_t> ids, visible;
        const MtaCompanionActor* local = nullptr;
        for (const auto& actor : snapshot.actors) {
            if (!valid(actor) || !ids.insert(actor.id).second) return false;
            if (actor.id == snapshot.local_id) local = &actor;
            else {
                if (!owned_.count(actor.id) && world_.remote_player_skin(actor.id))
                    return false;
                visible.insert(actor.id);
            }
        }
        if (!local) return false;
        const auto radians = [](double degrees) { return degrees * 0.017453292519943295; };
        if (!sequence_) {
            world_.set_interior(0);
            world_.set_virtual_world(65001);
            world_.set_local_player_id(local->id);
            world_.set_local_skin(local->model);
            world_.set_controllable(false);
            world_.reset_local_occupancy();
            local_id_ = local->id;
        }
        // The server supplies the exact pose. Do not integrate client-side
        // velocity or invent a collision correction.
        world_.teleport_local(local->position, false);
        world_.set_local_facing(radians(local->yaw_degrees));
        for (auto id : owned_) if (!visible.count(id)) world_.remove_remote_player(id);
        for (const auto& actor : snapshot.actors)
            if (visible.count(actor.id))
                world_.apply_remote_player(actor.id, actor.position,
                    static_cast<float>(radians(actor.yaw_degrees)), actor.model);
        owned_.swap(visible);
        sequence_ = snapshot.sequence;
        return true;
    }

    // The native host may sample this normalized direction for the resource's
    // next step request. Input never directly moves an authoritative actor.
    void update(GameplayInput input, double elapsed) {
        direction_ = {};
        if (!sequence_) return;
        if (std::isfinite(input.strafe) && std::isfinite(input.forward)) {
            const auto x = std::clamp(input.strafe, -1.0, 1.0);
            const auto y = std::clamp(input.forward, -1.0, 1.0);
            const auto length = std::max(1.0, std::hypot(x, y));
            direction_ = {x / length, y / length};
        }
        world_.advance_companion_view(elapsed);
    }

    std::array<double, 2> direction() const noexcept { return direction_; }
    bool active() const noexcept { return sequence_.has_value(); }
    void clear() noexcept {
        if (sequence_) {
            for (auto id : owned_) world_.remove_remote_player(id);
            world_.reset_local_occupancy();
            world_.set_local_player_id(0);
            world_.set_local_skin(0);
            world_.set_virtual_world(0);
            world_.set_controllable(true);
        }
        owned_.clear();
        sequence_.reset();
        local_id_ = 0;
        direction_ = {};
    }
private:
    static bool valid(const MtaCompanionActor& actor) {
        const auto between = [](double value, double low, double high) {
            return std::isfinite(value) && value >= low && value <= high;
        };
        return actor.id >= 1 && actor.id <= 16 && actor.model == 7 &&
               between(actor.position[0], 1575.99, 1624.01) &&
               between(actor.position[1], -2524.01, -2475.99) &&
               between(actor.position[2], 13.54, 13.56) &&
               between(actor.yaw_degrees, 0, 360);
    }
    GameplayWorld& world_;
    std::set<std::uint16_t> owned_;
    std::optional<std::uint32_t> sequence_;
    std::uint16_t local_id_ = 0;
    std::array<double, 2> direction_{};
};
}
