#pragma once
#include "aura/gameplay_files.hpp"
#include "aura/mobile_input.hpp"
#include "aura/samp_session.hpp"
#include "AudioBank.h"
#include "RadioStream.h"

namespace aura {
// Host owns this session. Only input methods may be called from the UI thread;
// tick, frame and destruction must be serialized on the render thread.
class GameplaySession {
public:
    GameplaySession(const std::string& game_dir, std::array<double,3> spawn, unsigned interior)
        : files_(discover_game_assets(game_dir), spawn, interior) {}
    GameplaySession(const std::string& ide,const std::string& ipl,
                    const std::string& img,const std::vector<std::string>& cols,
                    std::array<double,3> spawn,unsigned interior,
                    const std::string& timecyc = {}, const std::string& water = {})
        : files_(ide,ipl,img,cols,spawn,interior,{},timecyc,water) {}
    void set_character(rw::Mesh mesh,std::vector<rw::Texture> textures) { files_.world().set_character(std::move(mesh),std::move(textures)); }
    void load_character(const std::string& dff,const std::string& txd) { files_.load_character(dff,txd); }
    void set_animated_character(AnimatedCharacter character,std::vector<rw::Texture> textures) { files_.world().set_animated_character(std::move(character),std::move(textures)); }
    void load_animated_character(rw::Mesh mesh,std::vector<rw::Frame> frames,
        SkinBinding skin,const std::string& txd,const std::string& ifp,
        const std::map<Locomotion,std::string>& names) {
        files_.load_animated_character(std::move(mesh),std::move(frames),std::move(skin),txd,ifp,names);
    }
    void load_animated_dff(const std::string& dff,const std::string& txd,const std::string& ifp,
        const std::map<Locomotion,std::string>& names) {
        files_.load_animated_dff(dff,txd,ifp,names);
    }
    // Provisional ped.ifp names; custom packs can supply their own mapping.
    void load_animated_dff(const std::string& dff,const std::string& txd,const std::string& ifp) {
        load_animated_dff(dff,txd,ifp,{{Locomotion::idle,"IDLE_stance"},
            {Locomotion::walk,"WALK_player"},{Locomotion::sprint,"SPRINT_civi"},
            {Locomotion::crouch_idle,"WEAPON_crouch"},{Locomotion::crouch_walk,"Crouch_Roll_L"},
            {Locomotion::airborne,"JUMP_glide"}});
    }
    void spawn_vehicle(VehiclePool::Id id,VehicleState state,rw::Mesh mesh,std::vector<rw::Texture> textures) {
        files_.world().spawn_vehicle(id,state,std::move(mesh),std::move(textures));
    }
    void load_vehicle(VehiclePool::Id id,const std::string& dff,const std::string& txd) {
        files_.load_vehicle(id,dff,txd);
    }
    bool toggle_vehicle(){return files_.world().toggle_vehicle();}
    bool driving() const{return files_.world().driving();}
    bool load_audio(const std::string& directory) { return sfx_.load(directory) && radio_table_.load(directory); }
    bool open_radio_track(std::size_t track) { return radio_.openTrack(radio_table_, track); }
    bool load_population(const std::string& paths, const std::string& popcycle,
                         const std::string& car_groups) {
        return files_.world().load_population(paths, popcycle, car_groups);
    }
    std::size_t traffic_node_count() const noexcept { return files_.world().traffic_node_count(); }
    void clear_character() { files_.world().clear_character(); }
    MobileInput& input() {return input_;}
    void tick(double elapsed) {
        if(!std::isfinite(elapsed)||elapsed<0)
            throw std::runtime_error("Invalid frame interval");
        if(elapsed==0)return;
        // Drop excessive elapsed time after suspension rather than simulating
        // a large backlog on the render thread.
        auto& world = files_.world();
        const auto input = input_.consume();
        const double step = std::min(elapsed, 0.1);
        const auto previous = world.walker().feet;
        const bool was_driving = world.driving();

        if (network_.state() == SampConnectionState::connected) {
            // Keep receive work bounded and avoid blocking the render thread.
            for (unsigned i = 0; i < 8; ++i)
                if (poll_samp() == SampPacketKind::ignored) break;
            network_.retransmit_due();
        }
        world.update(input, step);
        if (network_.state() != SampConnectionState::connected || world.driving()) return;

        const auto& position = world.walker().feet;
        const auto velocity_scale = was_driving ? 0.0 : 1.0 / (step * 50.0);
        SampFootSync snapshot;
        for (unsigned axis = 0; axis < 3; ++axis) {
            snapshot.position[axis] = static_cast<float>(position[axis]);
            snapshot.velocity[axis] = static_cast<float>((position[axis] - previous[axis]) * velocity_scale);
        }
        const auto half_heading = world.heading() * -0.5;
        snapshot.rotation[2] = static_cast<float>(std::sin(half_heading));
        snapshot.rotation[3] = static_cast<float>(std::cos(half_heading));
        snapshot.left_right = static_cast<std::uint16_t>(std::lround(input.strafe * 128));
        snapshot.up_down = static_cast<std::uint16_t>(std::lround(-input.forward * 128));
        constexpr std::uint16_t crouch_key = 2, sprint_key = 8, jump_key = 32;
        if (input.crouch) snapshot.keys |= crouch_key;
        if (input.sprint) snapshot.keys |= sprint_key;
        if (input.jump || input.jump_edge) snapshot.keys |= jump_key;

        const auto now = std::chrono::steady_clock::now();
        if (now >= next_foot_sync_) {
            network_.send_foot_sync(snapshot);
            next_foot_sync_ = now + std::chrono::milliseconds(33);
        }
    }
    PreviewScene frame() const {return files_.world().frame();}
    WalkerState player() const {return files_.world().walker();}
    void apply_remote_player(const SampPlayerSpawn& spawn) {
        constexpr float radians_per_degree = 0.017453292519943295f;
        files_.world().apply_remote_player(spawn.player_id, spawn.position,
                                          spawn.yaw * radians_per_degree);
    }
    void remove_remote_player(std::uint16_t id) { files_.world().remove_remote_player(id); }
    bool connect_samp(const SampEndpoint& endpoint, const char* nickname,
                     std::uint32_t challenge, std::uint32_t timeout_ms = 2000) {
        disconnect_samp();
        return network_.connect(endpoint, nickname, challenge, timeout_ms);
    }
    SampPacketKind poll_samp(std::uint32_t timeout_ms = 0) {
        const auto event = network_.poll(timeout_ms);
        if (event.kind == SampPacketKind::rpc) {
            SampPlayerSpawn spawn;
            if (decode_samp_player_spawn(event.rpc, spawn)) apply_remote_player(spawn);
            std::uint16_t player_id = 0;
            std::uint8_t reason = 0;
            if (decode_samp_quit(event.rpc, player_id, reason)) remove_remote_player(player_id);
            if (event.rpc.id == 163 && event.rpc.payload.size() == 2)
                remove_remote_player(event.rpc.payload[0] | (event.rpc.payload[1] << 8));
        }
        if (event.movement) {
            const auto& sync = *event.movement;
            const auto& p = sync.position;
            const auto& q = sync.rotation;
            const auto heading = -std::atan2(2 * (q[3] * q[2] + q[0] * q[1]),
                                            1 - 2 * (q[1] * q[1] + q[2] * q[2]));
            files_.world().move_remote_player(sync.player_id, {p[0], p[1], p[2]}, heading);
        }
        return event.kind;
    }
    void disconnect_samp() noexcept {
        network_.disconnect();
        files_.world().clear_remote_players();
        next_foot_sync_ = {};
    }
private:
    GameplayFiles files_;
    MobileInput input_;
    SampClientSession network_;
    std::chrono::steady_clock::time_point next_foot_sync_{};
    SfxBanks sfx_;
    TrackTable radio_table_;
    RadioStream radio_;
};
}
