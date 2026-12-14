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
        files_.world().update(input_.consume(),std::min(elapsed,0.1));
    }
    PreviewScene frame() const {return files_.world().frame();}
    WalkerState player() const {return files_.world().walker();}
    void apply_remote_player(const SampPlayerSpawn& spawn) {
        files_.world().apply_remote_player(spawn.player_id, spawn.position, spawn.yaw);
    }
    void remove_remote_player(std::uint16_t id) { files_.world().remove_remote_player(id); }
    bool connect_samp(const SampEndpoint& endpoint, const char* nickname,
                     std::uint32_t challenge, std::uint32_t timeout_ms = 2000) {
        return network_.connect(endpoint, nickname, challenge, timeout_ms);
    }
    SampPacketKind poll_samp(std::uint32_t timeout_ms = 0) {
        const auto event = network_.poll(timeout_ms);
        if (event.kind == SampPacketKind::rpc) {
            if (const auto* spawn = network_.local_spawn()) apply_remote_player(*spawn);
            std::uint16_t player_id = 0;
            std::uint8_t reason = 0;
            if (decode_samp_quit(event.rpc, player_id, reason)) remove_remote_player(player_id);
        }
        return event.kind;
    }
    void disconnect_samp() noexcept { network_.disconnect(); }
private:
    GameplayFiles files_;
    MobileInput input_;
    SampClientSession network_;
    SfxBanks sfx_;
    TrackTable radio_table_;
    RadioStream radio_;
};
}
