#pragma once
#include "aura/gameplay_world.hpp"
#include "aura/mta_session.hpp"
#include <set>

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
        return true;
    }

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
    std::set<std::uint16_t> owned_;
};

// Keep the adapters alive through cancellation, including on host teardown.
class MtaGameplay {
    std::shared_ptr<MtaTransport> transport_;
    std::shared_ptr<ResourceTransport> downloads_;
    MtaWorldPlayers players_;
public:
    MtaClientSession session;
    MtaGameplay(GameplayWorld& world, std::shared_ptr<MtaTransport> transport,
                std::shared_ptr<ResourceTransport> downloads, MtaClientSession::Verifier verify)
        : transport_(std::move(transport)), downloads_(std::move(downloads)), players_(world),
          session(transport_.get(), downloads_.get(), std::move(verify), &players_) {}
};
}
