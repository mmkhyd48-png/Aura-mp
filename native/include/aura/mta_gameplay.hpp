#pragma once
#include "aura/gameplay_world.hpp"
#include "aura/mta_session.hpp"
#include <set>
#include <utility>

namespace aura {
// One adapter per world. Input is a complete, decoded roster in engine units.
// Transport-level element IDs and rotations must be normalized by the caller.
class MtaWorldPlayers final : public MtaPlayerSink {
public:
    explicit MtaWorldPlayers(GameplayWorld& world) : world_(world) {}

    bool spawn(const MtaPlayer& local) override {
        if (!valid(local)) return false;
        world_.set_interior(local.interior);
        world_.set_virtual_world(local.dimension);
        world_.set_local_player_id(local.id);
        world_.set_local_skin(local.model);
        world_.teleport_local(local.position);
        world_.set_local_facing(local.yaw_radians);
        new_spawn_ = true;
        return true;
    }

    bool consume_spawn() noexcept { return std::exchange(new_spawn_, false); }

    bool replace(const std::vector<MtaPlayer>& roster) override {
        if (roster.size() > 4096) return false;
        std::set<std::uint16_t> seen, visible;
        for (const auto& player : roster) {
            if (!seen.insert(player.id).second || !valid(player)) return false;
            if (player.id == world_.local_player_id() || player.interior != world_.interior() ||
                player.dimension != world_.virtual_world()) continue;
            // Don't take ownership of a player already managed by another producer.
            if (!owned_.count(player.id) && world_.remote_player_skin(player.id)) return false;
            visible.insert(player.id);
        }
        for (auto id : owned_) if (!visible.count(id)) world_.remove_remote_player(id);
        for (const auto& player : roster) {
            if (!visible.count(player.id)) continue;
            world_.apply_remote_player(player.id, player.position, player.yaw_radians, player.model);
        }
        owned_.swap(visible);
        return true;
    }

    void clear() noexcept override {
        for (auto id : owned_) world_.remove_remote_player(id);
        owned_.clear();
        world_.set_local_player_id(0);
        world_.set_local_skin(0);
    }
private:
    static bool valid(const MtaPlayer& player) {
        return std::isfinite(player.yaw_radians) &&
               std::all_of(player.position.begin(), player.position.end(),
                           [](double value) { return std::isfinite(value); });
    }
    GameplayWorld& world_;
    bool new_spawn_ = false;
    std::set<std::uint16_t> owned_;
};

// Keep the adapters alive through cancellation, including on host teardown.
class MtaGameplay {
    GameplayWorld& world_;
    std::shared_ptr<MtaTransport> transport_;
    std::shared_ptr<ResourceTransport> downloads_;
    MtaWorldPlayers players_;
    std::optional<MtaMovement> last_;
    double elapsed_ = 0;
    bool pending_jump_ = false;
public:
    MtaClientSession session;
    MtaGameplay(GameplayWorld& world, std::shared_ptr<MtaTransport> transport,
                std::shared_ptr<ResourceTransport> downloads, MtaClientSession::Verifier verify)
        : world_(world), transport_(std::move(transport)), downloads_(std::move(downloads)), players_(world),
          session(transport_.get(), downloads_.get(), std::move(verify), &players_) {}

    void update(GameplayInput input, double step) {
        if (session.state() != MtaState::spawned) return;
        if (players_.consume_spawn()) {
            last_.reset();
            elapsed_ = 0;
            pending_jump_ = false;
        }
        if (!std::isfinite(step) || step <= 0) return;
        if (!world_.controllable()) input = {};
        world_.update(input, step);
        elapsed_ += step;
        pending_jump_ |= input.jump || input.jump_edge;
        const auto driver = world_.driver_vehicle();
        const auto passenger = world_.passenger_vehicle();
        MtaMovement snapshot;
        if (driver || passenger) {
            snapshot.mode = driver ? MtaMovement::Mode::driver : MtaMovement::Mode::passenger;
            snapshot.vehicle = driver ? *driver : *passenger;
            snapshot.seat = driver ? 0 : world_.passenger_seat();
        }
        const bool changed = !last_ || last_->mode != snapshot.mode ||
                             last_->vehicle != snapshot.vehicle || last_->seat != snapshot.seat;
        // Host sampling policy. Send seat transitions immediately and coalesce long frames.
        if (!changed && elapsed_ < 0.05) return;
        snapshot.position = world_.interaction_position();
        snapshot.yaw = snapshot.vehicle ? world_.vehicle(snapshot.vehicle).yaw : world_.heading();
        snapshot.forward = input.forward;
        snapshot.strafe = input.strafe;
        snapshot.jump = pending_jump_;
        snapshot.sprint = input.sprint;
        snapshot.crouch = input.crouch;
        if (!changed) {
            for (unsigned axis = 0; axis < 3; ++axis)
                snapshot.velocity[axis] = (snapshot.position[axis] - last_->position[axis]) / elapsed_;
        }
        if (session.send_movement(snapshot)) {
            last_ = snapshot;
            elapsed_ = 0;
            pending_jump_ = false;
        }
    }
};
}
