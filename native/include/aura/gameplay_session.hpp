#pragma once
#include "aura/gameplay_files.hpp"
#include "aura/mobile_input.hpp"
#include "aura/samp_session.hpp"
#include "aura/mta_gameplay.hpp"
#include "aura/mta_companion.hpp"
#include "aura/audio_playback.hpp"
#include "aura/resource_transport.hpp"
#include "aura/diagnostics.hpp"
#include <deque>
#include <future>
#include <thread>
#include <filesystem>
#include <unordered_set>
#include <unordered_map>
#include <mutex>
#include <memory>
#include <fstream>

namespace aura {
// Host owns this session. Only input methods may be called from the UI thread;
// tick, frame and destruction must be serialized on the render thread.
class GameplaySession {
public:
    ~GameplaySession() { cancel_resource_downloads(); }
    GameplaySession(const std::string& game_dir, std::array<double,3> spawn, unsigned interior,
                    bool multiplayer = false, GameplayWorldLimits limits = {})
        : files_(discover_game_assets(game_dir), spawn, interior, limits, !multiplayer),
          multiplayer_(multiplayer), game_directory_(game_dir) { diagnostics_.add("engine initialized"); diagnostics_.add("game resources discovered");
        // Discovered packs use the same prepared original character for
        // offline gameplay, SA-MP and opt-in MTA companion views.
        if(files_.load_default_animated_character(game_dir))
            diagnostics_.add("original animated character loaded");
        else files_.load_default_character();
        // Optional original navigation and population files may be imported as
        // a separate private ZIP. Never create ambient actors on servers.
        if(multiplayer)files_.world().set_traffic_authority(TrafficSimulation::Authority::server_managed);
        const auto root=std::filesystem::path(game_dir);
        for(const auto& layout:{root,root/"data"}){
            const auto paths=layout/"paths",pop=layout/"popcycle.dat",groups=layout/"cargrp.dat";
            std::error_code ec;
            if(!std::filesystem::is_directory(paths,ec)||std::filesystem::is_symlink(paths,ec))continue;
            if(!std::filesystem::is_regular_file(pop,ec)||std::filesystem::is_symlink(pop,ec)||
               !std::filesystem::is_regular_file(groups,ec)||std::filesystem::is_symlink(groups,ec))continue;
            const auto pop_size=std::filesystem::file_size(pop,ec);
            if(ec||pop_size==0||pop_size>1024*1024)continue;
            const auto groups_size=std::filesystem::file_size(groups,ec);
            if(ec||groups_size==0||groups_size>1024*1024)continue;
            if(files_.world().load_population(paths.string(),pop.string(),groups.string())){
                diagnostics_.add("original navigation and population loaded");
                break;
            }
        }
        if (!multiplayer && interior==0) {
            starter_vehicle_=files_.spawn_local_original_vehicle(1,400) ||
                             files_.spawn_local_original_vehicle(1,411);
            if (starter_vehicle_) diagnostics_.add("original offline starter vehicle loaded");
        }
    }
    std::string diagnostic_log() const { return diagnostics_.copy(); }
    void diagnostic_event(const std::string& event) { diagnostics_.add(event); }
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
    bool load_custom_vehicle(VehiclePool::Id id,const std::string& dff,const std::string& txd) {
        return files_.load_custom_vehicle(id,dff,txd);
    }
    bool load_custom_object_model(std::int32_t model, const std::string& dff, const std::string& txd) { return files_.load_custom_object_model(model, dff, txd); }
    std::optional<std::pair<std::string,std::string>> standard_object_model(std::int32_t model) const { return files_.standard_object_model(model); }
    const Carcols& carcols() const noexcept { return files_.carcols(); }
    bool load_standard_object_model(std::int32_t model) { return files_.load_standard_object_model(model); }
    bool load_cached_object_model(std::int32_t model, const std::string& cache_dir) {
        const auto base = std::filesystem::path(cache_dir) / std::to_string(model);
        return load_custom_object_model(model, base.string() + ".dff", base.string() + ".txd");
    }
    bool cache_and_load_custom_vehicle(VehiclePool::Id id, const std::string& dff,
                                       const std::string& txd, const std::string& cache_dir) {
        try {
            if (cache_dir.empty()) return false;
            std::filesystem::create_directories(cache_dir);
            const auto dff_dst=std::filesystem::path(cache_dir)/(std::to_string(id)+".dff");
            const auto txd_dst=std::filesystem::path(cache_dir)/(std::to_string(id)+".txd");
            const auto dff_tmp=dff_dst.string()+".part", txd_tmp=txd_dst.string()+".part";
            std::filesystem::copy_file(dff,dff_tmp,std::filesystem::copy_options::overwrite_existing);
            std::filesystem::copy_file(txd,txd_tmp,std::filesystem::copy_options::overwrite_existing);
            if (std::filesystem::file_size(dff_tmp)==0 || std::filesystem::file_size(txd_tmp)==0) return false;
            std::filesystem::rename(dff_tmp,dff_dst); std::filesystem::rename(txd_tmp,txd_dst);
            return files_.load_custom_vehicle(id,dff_dst.string(),txd_dst.string());
        } catch (const std::filesystem::filesystem_error&) { return false; }
    }
    bool toggle_vehicle(){return !companion_ && files_.world().toggle_vehicle();}
    bool toggle_passenger(){return !companion_ && files_.world().toggle_passenger();}
    bool driving() const{return files_.world().driving();}
    bool starter_vehicle_available() const noexcept {return starter_vehicle_;}
    bool swimming() const noexcept { return files_.world().locomotion() == Locomotion::swimming; }
    void set_graphics_settings(GraphicsSettings settings) { files_.world().set_graphics_settings(settings); }
    const GraphicsSettings& graphics_settings() const noexcept { return files_.world().graphics_settings(); }
    std::uint8_t local_health() const noexcept { return local_health_; }
    std::uint8_t local_armour() const noexcept { return local_armour_; }
    std::uint32_t local_money() const noexcept { return local_money_; }
    bool local_dead() const noexcept { return local_dead_; }
    // Applies a server-authoritative health update and performs the local
    // death transition exactly once. A positive health update never resurrects
    // the actor; only the subsequent authoritative spawn RPC does that.
    void apply_server_health(float health) noexcept {
        if (!std::isfinite(health) || health < 0 || health > 100) return;
        const auto value = static_cast<std::uint8_t>(std::lround(health));
        if (local_dead_ && value > 0) return;
        const bool died = value == 0 && !local_dead_;
        local_health_ = value;
        if (!died) return;
        local_dead_ = true;
        pending_samp_keys_=0;
        input_.reset();
        files_.world().reset_local_occupancy();
        announced_vehicle_.reset();
        diagnostics_.add("local player death received");
    }
    void apply_server_armour(float armour) noexcept {
        if (!std::isfinite(armour) || armour < 0 || armour > 100) return;
        local_armour_ = static_cast<std::uint8_t>(std::lround(armour));
    }
    bool load_audio(const std::string& directory) { return audio_.load(directory); }
    bool play_sfx(int bank, int sound, float gain = 1.0f) {
        return audio_.play(bank, sound, gain);
    }
    std::size_t read_mixed_frames(std::int16_t* output, std::size_t frames) { return audio_.read_mixed(output, frames); }
    bool open_radio_track(std::size_t track) { return audio_.open_track(track); }
    std::size_t read_radio_frames(std::int16_t* output, std::size_t frames) {
        return audio_.read_track(output, frames);
    }
    int radio_channels() const noexcept { return audio_.channels(); }
    int radio_rate() const noexcept { return audio_.rate(); }
    bool load_population(const std::string& paths, const std::string& popcycle,
                         const std::string& car_groups) {
        return files_.world().load_population(paths, popcycle, car_groups);
    }
    std::size_t traffic_node_count() const noexcept { return files_.world().traffic_node_count(); }
    void clear_character() { files_.world().clear_character(); }
    MobileInput& input() {return input_;}
    void suspend() noexcept { suspended_ = true; input_.reset(); }
    void resume() noexcept { suspended_ = false; }
    bool suspended() const noexcept { return suspended_; }
    void memory_warning() noexcept { files_.world().trim_memory(); audio_.trim(); diagnostics_.add("memory warning: released streamed assets"); }
    void enable_background_samp() noexcept { background_samp_=true; }
    // Service network admission/reliability independently from simulation
    // and GPU submission. The host must serialize this with other session
    // operations, but it may run while an immutable frame is drawn elsewhere.
    void service_samp_network() {
        if (suspended_ || companion_ || mta_) return;
        finish_samp_connection();
        if(network_->state()!=SampConnectionState::connected) {
            if(network_->play_state()==SampPlayState::failed)clear_samp_world();
            return;
        }
        for (unsigned i = 0; i < 16; ++i)
            if (poll_samp() == SampPacketKind::ignored) break;
        network_->retransmit_due();
        if (network_->play_state() == SampPlayState::failed) clear_samp_world();
    }
    void tick(double elapsed) {
        if(!std::isfinite(elapsed)||elapsed<0)
            throw std::runtime_error("Invalid frame interval");
        if (suspended_) return;
        if (companion_) {
            companion_->update(input_.consume(), std::min(elapsed, 0.1));
            return;
        }
        if (mta_) {
            mta_->session.tick(monotonic_ms());
            mta_->update(input_.consume(), std::min(elapsed, 0.1));
            return;
        }
        finish_samp_connection();
        if(elapsed==0)return;
        // Drop excessive elapsed time after suspension rather than simulating
        // a large backlog on the render thread.
        auto& world = files_.world();
        const double step = std::min(elapsed, 0.1);
        for (auto& entry : network_objects_) advance_object(entry.second,step);
        for (const auto& [id, object] : network_objects_) { if (standard_model_attempted_.insert(object.model).second) (void)files_.load_standard_object_model(object.model); world.bind_standard_network_model(object.model); world.set_network_object(id, object.model, object.position, object.rotation); }
        service_samp_network();
        auto input = input_.consume();
        if(!world.controllable()){input={};pending_samp_keys_=0;}
        if (multiplayer_ && (network_->play_state() != SampPlayState::playing || !local_spawned_)) return;
        if (local_dead_) {
            // Keep a dead actor stationary and stop advertising movement until
            // the server sends the next spawn sequence.
            input_.reset();
            return;
        }
        const auto previous_vehicle = world.driver_vehicle();
        const auto previous = previous_vehicle ? world.vehicle(*previous_vehicle).position : world.walker().feet;
        world.update(input, step);
        // open.mp dispatches authoritative checkpoint events from position sync.
        for (bool race : {false,true}) {
            if (auto entered=world.checkpoint_transition(race))
                diagnostics_.add(race ? (*entered ? "Entered race checkpoint" : "Left race checkpoint")
                                      : (*entered ? "Entered checkpoint" : "Left checkpoint"));
        }
        if (network_->state() == SampConnectionState::connected) {
            if (auto pickup=world.pickup_at_player(); pickup && collected_pickups_.insert(*pickup).second)
                (void)network_->send_pickup_collected(*pickup);
        }
        if (network_->state() != SampConnectionState::connected) return;
        const auto driver = world.driver_vehicle();
        if (driver != announced_vehicle_) {
            pending_samp_keys_=0;
            if (announced_vehicle_ && !network_->notify_vehicle(*announced_vehicle_, false)) return;
            announced_vehicle_.reset();
            if (driver && !network_->notify_vehicle(*driver, true)) return;
            announced_vehicle_ = driver;
        }
        const auto& position = driver ? world.vehicle(*driver).position : world.walker().feet;
        const auto velocity_scale = previous_vehicle == driver ? 1.0 / (step * 50.0) : 0.0;
        SampFootSync snapshot;
        for (unsigned axis = 0; axis < 3; ++axis) {
            snapshot.position[axis] = static_cast<float>(position[axis]);
            snapshot.velocity[axis] = static_cast<float>((position[axis] - previous[axis]) * velocity_scale);
        }
        const auto half_heading = (driver ? world.vehicle(*driver).yaw : world.heading()) * -0.5;
        snapshot.rotation[2] = static_cast<float>(std::sin(half_heading));
        snapshot.rotation[3] = static_cast<float>(std::cos(half_heading));
        snapshot.left_right = static_cast<std::uint16_t>(std::lround(input.strafe * 128));
        snapshot.up_down = static_cast<std::uint16_t>(std::lround((driver ? ((input.crouch||input.handbrake) ? 1 : input.sprint ? -1 : 0) : -input.forward) * 128));
        snapshot.keys=samp_mobile_keys(input,driver.has_value());
        // Keep a short button tap until the next 33ms network sync. This
        // preserves GTA-style context keys even when input ticks are faster.
        pending_samp_keys_|=snapshot.keys;

        const auto now = std::chrono::steady_clock::now();
        if (now >= next_foot_sync_) {
            snapshot.keys|=pending_samp_keys_;pending_samp_keys_=0;
            if (driver) {
                SampVehicleSync vehicle;
                vehicle.vehicle_id = static_cast<std::uint16_t>(*driver);
                vehicle.driver = snapshot;
                const auto health = vehicle_health_.find(*driver);
                if (health != vehicle_health_.end()) vehicle.vehicle_health = health->second;
                network_->send_vehicle_sync(vehicle);
            } else if (world.passenger_vehicle()) {
                const auto& vehicle = world.vehicle(*world.passenger_vehicle());
                SampPassengerSync passenger;
                passenger.player_id = 0;
                passenger.vehicle_id = static_cast<std::uint16_t>(*world.passenger_vehicle());
                passenger.drive_by_seat_weapon = world.passenger_seat();
                const auto seat = world.passenger_position().value_or(vehicle.position);
                passenger.position = {static_cast<float>(seat[0]), static_cast<float>(seat[1]), static_cast<float>(seat[2])};
                passenger.left_right = snapshot.left_right; passenger.up_down = snapshot.up_down; passenger.keys = snapshot.keys;
                network_->send_passenger_sync(passenger);
            } else {
                network_->send_foot_sync(snapshot);
            }
            next_foot_sync_ = now + std::chrono::milliseconds(33);
        }
    }
    static void advance_object(SampObjectUpdate& o,double step) {
        if (!o.moving) return;
        auto delta=[&](unsigned i){return double(o.target_position[i])-o.position[i];};
        const double distance=std::hypot(delta(0),delta(1),delta(2));
        if (distance<=step*o.move_speed) {
            o.position=o.target_position; o.rotation=o.target_rotation; o.moving=false;
            return;
        }
        const double fraction=step*o.move_speed/distance;
        for (unsigned i=0;i<3;++i) {
            o.position[i]+=delta(i)*fraction;
            o.rotation[i]+=(double(o.target_rotation[i])-o.rotation[i])*fraction;
        }
    }
    PreviewScene frame() const {return files_.world().frame();}
    std::vector<float> water_surface() const { return build_water_surface(files_.environment().water_polygons()); }
    WalkerState player() const {return files_.world().walker();}
    double player_heading() const noexcept { return files_.world().heading(); }
    void set_interior(unsigned interior) { files_.world().set_interior(interior); network_objects_.clear(); standard_model_attempted_.clear(); collected_pickups_.clear(); }
    unsigned interior() const noexcept { return files_.world().interior(); }
    void set_virtual_world(std::int32_t world) noexcept { files_.world().set_virtual_world(world); network_objects_.clear(); standard_model_attempted_.clear(); collected_pickups_.clear(); }
    std::int32_t virtual_world() const noexcept { return files_.world().virtual_world(); }
    void set_checkpoint(GameplayCheckpoint checkpoint) { files_.world().set_checkpoint(std::move(checkpoint)); }
    void clear_checkpoint() noexcept { files_.world().clear_checkpoint(); }
    void set_map_icon(GameplayMapIcon icon) { files_.world().set_map_icon(std::move(icon)); }
    void remove_map_icon(std::uint8_t id) noexcept { files_.world().remove_map_icon(id); }
    std::optional<std::int32_t> pickup_at_player() const { return files_.world().pickup_at_player(); }
    bool checkpoint_at_player() const { return files_.world().checkpoint_at_player(); }
    void set_camera_override(PreviewCamera camera, bool interpolate=true) { files_.world().set_camera_override(camera, interpolate); }
    void clear_camera_override() noexcept { files_.world().clear_camera_override(); }
    bool camera_override_active() const noexcept { return files_.world().camera_override_active(); }
    std::array<double,3> minimap_center() const { return files_.world().interaction_position(); }
    double minimap_heading() const {
        if(auto driver=files_.world().driver_vehicle())return files_.world().vehicle(*driver).yaw;
        return files_.world().heading();
    }
    std::vector<std::array<float,2>> minimap_roads(double radius = 180.0) const { return files_.world().minimap_roads(minimap_center(), radius); }
    std::vector<std::array<float,4>> minimap_road_segments(double radius = 180.0) const { return files_.world().minimap_road_segments(minimap_center(),radius); }
    std::size_t navigation_nodes() const noexcept {return files_.world().traffic_node_count();}
    bool population_ready() const noexcept {return files_.world().population_ready();}
    const std::vector<TrafficAgent>& ambient_agents() const noexcept {return files_.world().traffic_agents();}
    std::vector<MinimapMarker> minimap_markers(double radius = 180.0) const { return files_.world().minimap_markers(minimap_center(), radius); }
    void apply_remote_player(const SampPlayerSpawn& spawn) {
        ensure_stock_skin(spawn.skin,spawn.custom_skin);
        constexpr float radians_per_degree = 0.017453292519943295f;
        files_.world().apply_remote_player(spawn.player_id, spawn.position,
                                          spawn.yaw * radians_per_degree, spawn.skin, spawn.custom_skin);
    }
    bool has_stock_character(std::uint32_t id) const noexcept { return files_.world().has_stock_character(id); }
    void ensure_stock_skin(std::uint32_t id,std::uint32_t custom) {
        if(custom || id==7 || id>311 || game_directory_.empty() || !stock_skin_attempted_.insert(id).second) return;
        if(files_.load_stock_animated_character(game_directory_,id)) diagnostics_.add("original stock skin loaded: "+std::to_string(id));
    }
    std::optional<GameplayWorld::RemotePlayer> remote_player_state(std::uint16_t id) const {
        return files_.world().remote_player_state(id);
    }
    std::uint16_t local_player_id() const noexcept { return files_.world().local_player_id(); }
    void remove_remote_player(std::uint16_t id) { files_.world().remove_remote_player(id); }
    // Host-injected MTA adapter. No fallback to the SA-MP transport.
    bool start_mta(std::shared_ptr<MtaTransport> transport, std::shared_ptr<ResourceTransport> downloads,
                   MtaClientSession::Verifier verify, const std::string& host, std::uint16_t port,
                   std::string nickname, MtaClientSession::Authenticator authenticate) {
        if (mta_ || companion_ || pending_samp_.valid() || network_->state() != SampConnectionState::disconnected)
            return false;
        mta_ = std::make_unique<MtaGameplay>(files_.world(), std::move(transport),
                                            std::move(downloads), std::move(verify));
        if (mta_->session.start(host, port, std::move(nickname), std::move(authenticate), monotonic_ms()))
            return true;
        mta_.reset();
        return false;
    }
    MtaClientSession* mta_session() noexcept { return mta_ ? &mta_->session : nullptr; }
    void disconnect_mta() noexcept { mta_.reset(); input_.reset(); }
    // Dedicated companion render sessions use the host's authenticated
    // resource API, not MTA or SA-MP authentication/sync.
    bool start_mta_companion() {
        if (!multiplayer_ || companion_ || mta_ || pending_samp_.valid() ||
            network_->state() != SampConnectionState::disconnected) return false;
        files_.world().set_traffic_authority(TrafficSimulation::Authority::server_managed);
        companion_ = std::make_unique<MtaCompanionGameplay>(files_.world());
        input_.reset();
        return true;
    }
    bool apply_mta_companion(const MtaCompanionSnapshot& snapshot) {
        return companion_ && companion_->accept(snapshot);
    }
    std::array<double,2> mta_companion_direction() const noexcept {
        return companion_ && !suspended_ ? companion_->direction() : std::array<double,2>{};
    }
    void stop_mta_companion() noexcept { companion_.reset(); input_.reset(); }
    bool connect_samp(const SampEndpoint& endpoint, const char* nickname,
                     std::uint32_t challenge, std::uint32_t timeout_ms = 2000) {
        if (mta_ || companion_) return false;
        disconnect_samp();
        const auto connected=network_->connect(endpoint, nickname, challenge, timeout_ms);
        if(connected)files_.world().set_traffic_authority(TrafficSimulation::Authority::server_managed);
        if(connected&&background_samp_)network_->start_background_pump();
        return connected;
    }
    bool start_samp(SampEndpoint endpoint, std::string nickname, std::uint32_t challenge = 0) {
        if (mta_ || companion_) return false;
        finish_samp_connection();
        if (pending_samp_.valid()) return false;
        disconnect_samp();
        files_.world().set_traffic_authority(TrafficSimulation::Authority::server_managed);
        std::packaged_task<std::unique_ptr<SampClientSession>()> connect(
            [endpoint = std::move(endpoint), nickname = std::move(nickname), challenge] {
                auto session = std::make_unique<SampClientSession>();
                if (!session->connect(endpoint, nickname.c_str(), challenge))
                    session.reset();
                return session;
            });
        auto pending = connect.get_future();
        // The connection attempt owns only its socket and parameters.
        std::thread(std::move(connect)).detach();
        pending_samp_ = std::move(pending);
        connecting_ = true;
        return true;
    }
    const char* samp_status() const noexcept {
        if (connecting_) return "Connecting…";
        if (spawn_error_) return "Server spawn is outside the loaded collision map";
        if (connection_error_) return "Server connection handshake failed";
        switch (network_->play_state()) {
        case SampPlayState::disconnected: return "Disconnected";
        case SampPlayState::authenticating: return "Waiting for server login…";
        case SampPlayState::selecting_class: return "Selecting player class…";
        case SampPlayState::requesting_spawn: return "Waiting for spawn…";
        case SampPlayState::playing: return local_spawned_?"Playing":"Waiting for local spawn…";
        case SampPlayState::failed: return "Server session failed or timed out";
        }
        return "Disconnected";
    }
    bool send_samp_chat(const char* message) {
        return network_->play_state() == SampPlayState::playing && network_->send_chat(message);
    }
    bool send_samp_passenger_sync(const SampPassengerSync& sync) {
        return network_->send_passenger_sync(sync);
    }
    std::string take_samp_chat() {
        if (chat_.empty()) return {};
        auto message = std::move(chat_.front());
        chat_.pop_front();
        return message;
    }
    std::optional<SampDialog> take_samp_dialog() {
        auto result = std::move(dialog_);
        dialog_.reset();
        return result;
    }
    bool send_samp_dialog_response(const SampDialogResponse& response) {
        return network_->send_dialog_response(response);
    }
    bool select_samp_textdraw(std::uint16_t id, bool player_textdraw = false) {
        return network_->send_textdraw_selection(id, player_textdraw);
    }
    std::optional<SampTextDraw> take_samp_textdraw() {
        if (textdraws_.empty()) return std::nullopt;
        auto result = std::move(textdraws_.front()); textdraws_.pop_front(); return result;
    }
    const std::unordered_map<std::uint16_t, SampTextLabel>& samp_text_labels() const noexcept { return text_labels_; }
    bool apply_samp_text_label(const SampRpcMessage& rpc) {
        SampTextLabel label;
        if (!decode_samp_text_label(rpc, label)) return false;
        if (label.visible) text_labels_[label.wire_id] = std::move(label);
        else text_labels_.erase(label.wire_id);
        return true;
    }
    SampPacketKind poll_samp(std::uint32_t timeout_ms = 0) {
        const auto event = network_->poll(timeout_ms);
        if (event.kind == SampPacketKind::rpc) {
            if (auto spawn = network_->take_spawn()) {
                constexpr double radians_per_degree = 0.017453292519943295;
                if (!files_.world().spawn_local_player(spawn->position, spawn->yaw * radians_per_degree)) {
                    disconnect_samp();
                    spawn_error_ = true;
                    return event.kind;
                }
                files_.world().set_local_player_id(spawn->player_id);
                ensure_stock_skin(spawn->skin,spawn->custom_skin);
                files_.world().set_local_skin(spawn->skin, spawn->custom_skin);
                local_health_ = 100; local_armour_ = 0; local_dead_ = false;
                local_spawned_ = true;
                files_.world().clear_camera_attachment();
                files_.world().set_controllable(true);
                files_.world().set_special_action(0);
                files_.world().set_local_velocity({0, 0, 0});
                announced_vehicle_.reset();
                next_foot_sync_ = {};
                pending_samp_keys_=0;
                input_.reset();
                diagnostics_.add("local player spawned");
            }
            SampChatMessage chat;
            if (decode_samp_chat(event.rpc, chat) && !chat.text.empty()) {
                if (chat_.size() == 32) chat_.pop_front();
                chat_.push_back(std::move(chat.text));
            }
            SampDialog dialog;
            if (decode_samp_dialog(event.rpc, dialog)) dialog_ = std::move(dialog);
            if (event.rpc.id == 36 || event.rpc.id == 58) (void)apply_samp_text_label(event.rpc);
            SampTextDraw textdraw;
            if (decode_samp_textdraw(event.rpc, textdraw)) {
                if (textdraws_.size() >= 64) textdraws_.pop_front();
                textdraws_.push_back(std::move(textdraw));
            }
            if (event.model_request) {
                pending_model_request_ = *event.model_request;
                if (pending_model_request_->dff_checksum)
                    model_resources_[pending_model_request_->dff_checksum] =
                        ModelResource{pending_model_request_->new_id, pending_model_request_->type, 0, pending_model_request_->dff_size};
                if (pending_model_request_->txd_checksum)
                    model_resources_[pending_model_request_->txd_checksum] =
                        ModelResource{pending_model_request_->new_id, pending_model_request_->type, 1, pending_model_request_->txd_size};
            }
            if (event.model_url) {
                const auto& u = *event.model_url;
                const auto metadata = model_resources_.find(u.checksum);
                if (metadata == model_resources_.end()) return event.kind;
                ResourceRequest request{u.url, u.checksum,
                    metadata->second.expected_size, metadata->second.file_type,
                    metadata->second.model_id, metadata->second.model_type};
                request_resource(std::move(request));
            }
            SampObjectUpdate object;
            if (decode_samp_object(event.rpc, object)) {
                files_.world().remove_network_object(object.id);
                network_objects_[object.id]=object;
                files_.world().set_network_object(object.id,object.model,object.position,object.rotation);
                (void)files_.load_standard_object_collision(object.id,object.model,object.position,object.rotation);
            }
            if (decode_samp_object_move(event.rpc, object)) {
                auto it=network_objects_.find(object.id);
                if (it!=network_objects_.end()) {
                    auto& current=it->second;
                    current.position=object.position;
                    current.target_position=object.target_position;
                    current.target_rotation=object.target_rotation;
                    current.move_speed=object.move_speed;
                    current.moving=true;
                }
            }
            std::uint16_t object_id = 0; std::array<float,3> transform{};
            if (decode_samp_object_id(event.rpc, object_id)) {
                if (event.rpc.id==47) {
                    network_objects_.erase(object_id);
                    files_.world().remove_network_object(object_id);
                } else if (auto it=network_objects_.find(object_id); it!=network_objects_.end())
                    it->second.moving=false;
            }
            if (decode_samp_object_transform(event.rpc, object_id, transform)) {
                auto it = network_objects_.find(object_id); if (it != network_objects_.end()) {
                    if (event.rpc.id == 45) it->second.position = transform; else it->second.rotation = transform;
                    files_.world().set_network_object(object_id,it->second.model,it->second.position,it->second.rotation);
                }
            }
            apply_vehicle_rpc(event.rpc);
            SampPlayerSpawn spawn;
            if (decode_samp_player_spawn(event.rpc, spawn)) apply_remote_player(spawn);
            std::uint16_t player_id = 0;
            std::uint8_t reason = 0;
            if (decode_samp_quit(event.rpc, player_id, reason)) remove_remote_player(player_id);
            SampPlayerStateUpdate player_state;
            if (decode_samp_player_position(event.rpc, player_state)) {
                files_.world().teleport_local({player_state.position[0], player_state.position[1], player_state.position[2]}, event.rpc.id == 13);
                diagnostics_.add(event.rpc.id == 13 ? "server position find-z" : "server position update");
            }
            float facing = 0; if (decode_samp_player_facing(event.rpc, facing)) files_.world().set_local_facing(facing);
            SampPlayerVelocityUpdate velocity; if (decode_samp_player_velocity(event.rpc, velocity)) files_.world().set_local_velocity({velocity.velocity[0], velocity.velocity[1], velocity.velocity[2]});
            if (event.rpc.id == 161 && event.rpc.payload.size() == 1) files_.set_environment_state(event.rpc.payload[0], files_.world().weather());
            if (event.rpc.id == 169 && event.rpc.payload.size() == 1) files_.set_environment_state(files_.world().world_time(), event.rpc.payload[0]);
            if (event.rpc.id == 201 && event.rpc.payload.size() == 4) { float gravity=0; std::memcpy(&gravity, event.rpc.payload.data(), 4); if (std::isfinite(gravity) && gravity >= 0.1f && gravity <= 100.0f) files_.world().set_gravity(gravity); }
            SampPlayerControlUpdate control;
            if (decode_samp_player_controllable(event.rpc, control)) files_.world().set_controllable(control.controllable);
            SampPlayerSpecialActionUpdate action;
            if (decode_samp_player_special_action(event.rpc, action)) files_.world().set_special_action(action.action);
            SampPlayerAttachmentUpdate attachment;
            if (decode_samp_player_attachment(event.rpc, attachment)) {
                if (attachment.create) files_.world().set_player_attachment({attachment.player_id, attachment.index, attachment.model, attachment.bone, attachment.offset, attachment.rotation, attachment.scale, attachment.colour1, attachment.colour2});
                else files_.world().remove_player_attachment(attachment.player_id, attachment.index);
            }
            if (event.rpc.id == 87 && event.rpc.payload.size() == 2) {
                const auto id = static_cast<std::uint16_t>(event.rpc.payload[0] | (event.rpc.payload[1] << 8));
                if (id == files_.world().local_player_id()) files_.world().set_special_action(0);
                else (void)files_.world().clear_remote_animation(id);
            }
            SampPlayerStateUpdate skin_update;
            if (decode_samp_player_skin(event.rpc, skin_update)) {
                ensure_stock_skin(skin_update.skin,skin_update.custom?skin_update.custom_skin:0);
                if (skin_update.player_id == files_.world().local_player_id())
                    files_.world().set_local_skin(skin_update.skin, skin_update.custom ? skin_update.custom_skin : 0);
                else
                    (void)files_.world().set_remote_skin(skin_update.player_id, skin_update.skin, skin_update.custom ? skin_update.custom_skin : 0);
            }
            float player_health = 0, player_armour = 0;
            if (local_spawned_ && decode_samp_player_health(event.rpc, player_health)) apply_server_health(player_health);
            if (local_spawned_ && decode_samp_player_armour(event.rpc, player_armour)) apply_server_armour(player_armour);
            if (event.rpc.id == 163 && event.rpc.payload.size() == 2)
                remove_remote_player(event.rpc.payload[0] | (event.rpc.payload[1] << 8));
            SampCheckpointUpdate checkpoint;
            if (decode_samp_checkpoint(event.rpc, checkpoint)) {
                GameplayCheckpoint value; value.active=true; value.race=checkpoint.race; value.position={checkpoint.position[0],checkpoint.position[1],checkpoint.position[2]}; value.size={checkpoint.size,checkpoint.size,checkpoint.size}; set_checkpoint(value);
            } else if ((event.rpc.id == 37 || event.rpc.id == 39) && event.rpc.payload.empty())
                files_.world().clear_checkpoint(event.rpc.id==39);
            SampPickupUpdate pickup;
            if (decode_samp_pickup(event.rpc, pickup)) { collected_pickups_.erase(pickup.id); files_.world().set_pickup({pickup.id,pickup.model,pickup.type,{pickup.position[0],pickup.position[1],pickup.position[2]}}); }
            std::int32_t pickup_id=0; if (decode_samp_pickup_destroy(event.rpc,pickup_id)) { collected_pickups_.erase(pickup_id); files_.world().remove_pickup(pickup_id); }
            SampMapIconUpdate icon; if (decode_samp_map_icon(event.rpc, icon)) files_.world().set_map_icon({icon.id, icon.type, {icon.position[0], icon.position[1], icon.position[2]}, icon.colour, true});
            std::uint8_t icon_id=0; if (decode_samp_map_icon_remove(event.rpc, icon_id)) files_.world().remove_map_icon(icon_id);
            SampCameraUpdate camera;
            if (decode_samp_camera(event.rpc, camera)) {
                auto copy3 = [](std::array<double,3>& dst, const std::array<float,3>& src) { for (unsigned i=0;i<3;++i) dst[i]=src[i]; };
                if (event.rpc.id == 157) copy3(camera_position_, camera.position);
                else if (event.rpc.id == 158) { copy3(camera_target_, camera.target); set_camera_override({camera_position_, camera_target_, {0,0,1}, 70, 0.1, 1000}, camera.cut != 0); }
                else if (event.rpc.id == 82) { if (camera.position_set) copy3(camera_position_, camera.position); copy3(camera_target_, camera.target); set_camera_override({camera_position_, camera_target_, {0,0,1}, 70, 0.1, 1000}, camera.cut == 0); }
            } else if (event.rpc.id == 162) clear_camera_override();
            if (event.rpc.id == 81 && event.rpc.payload.size() == 2) files_.world().attach_camera_object(static_cast<std::uint16_t>(event.rpc.payload[0] | (event.rpc.payload[1] << 8)));
            if (event.rpc.id == 126 && event.rpc.payload.size() == 3) files_.world().spectate_player(static_cast<std::uint16_t>(event.rpc.payload[0] | (event.rpc.payload[1] << 8)));
            std::uint8_t interior=0; if (decode_samp_interior(event.rpc, interior)) set_interior(interior);
            std::int32_t virtual_world=0; if (decode_samp_virtual_world(event.rpc, virtual_world)) set_virtual_world(virtual_world);
            std::uint16_t spectate_vehicle=0; std::uint8_t spectate_mode=0; if (decode_samp_spectate_vehicle(event.rpc, spectate_vehicle, spectate_mode)) files_.world().spectate_vehicle(spectate_vehicle);
            SampVehicleStateUpdate vehicle_state;
            if (decode_samp_vehicle_position(event.rpc, vehicle_state)) (void)files_.world().set_network_vehicle_position(vehicle_state.vehicle_id, {vehicle_state.position[0], vehicle_state.position[1], vehicle_state.position[2]});
            if (decode_samp_vehicle_angle(event.rpc, vehicle_state)) (void)files_.world().set_network_vehicle_angle(vehicle_state.vehicle_id, vehicle_state.angle*0.017453292519943295);
            if (decode_samp_vehicle_velocity(event.rpc, vehicle_state)) (void)files_.world().set_network_vehicle_velocity(vehicle_state.vehicle_id, {vehicle_state.velocity[0], vehicle_state.velocity[1], vehicle_state.velocity[2]});
            if (decode_samp_vehicle_damage(event.rpc, vehicle_state)) (void)files_.world().set_network_vehicle_damage(vehicle_state.vehicle_id, vehicle_state.door_damage, vehicle_state.panel_damage, vehicle_state.light_damage, vehicle_state.tyre_damage);
        }
        if (event.movement) {
            const auto& sync = *event.movement;
            const bool local = local_spawned_ && sync.player_id == files_.world().local_player_id();
            if (local) {
                apply_server_health(sync.health);
                apply_server_armour(sync.armour);
            } else {
                const auto& p = sync.position;
                const auto& q = sync.rotation;
                const auto heading = -std::atan2(2 * (q[3] * q[2] + q[0] * q[1]),
                                                1 - 2 * (q[1] * q[1] + q[2] * q[2]));
                files_.world().set_remote_vehicle(sync.player_id, std::nullopt);
                files_.world().move_remote_player(sync.player_id, {p[0], p[1], p[2]}, heading);
                // GTA sync velocities are in units per 1/50 second, matching the local encoder.
                files_.world().set_remote_motion(sync.player_id,
                    {sync.velocity[0]*50.0,sync.velocity[1]*50.0,sync.velocity[2]*50.0},(sync.keys & 8U)!=0);
                files_.world().set_remote_animation(sync.player_id, sync.animation_id, sync.animation_flags);
            }
        }
        if (event.vehicle_movement) {
            const auto& sync = *event.vehicle_movement;
            const auto& p = sync.driver.position;
            const auto& q = sync.driver.rotation;
            const auto yaw = -std::atan2(2 * (q[3] * q[2] + q[0] * q[1]),
                                        1 - 2 * (q[1] * q[1] + q[2] * q[2]));
            files_.world().move_network_vehicle(sync.vehicle_id, {p[0], p[1], p[2]}, yaw);
            if (local_spawned_ && sync.driver.player_id == files_.world().local_player_id()) {
                apply_server_health(sync.driver.health);
                apply_server_armour(sync.driver.armour);
            } else {
                files_.world().set_remote_vehicle(sync.driver.player_id, sync.vehicle_id);
                files_.world().move_remote_player(sync.driver.player_id, {p[0], p[1], p[2]}, yaw);
                if (auto found = vehicle_health_.find(sync.vehicle_id); found != vehicle_health_.end())
                    found->second = sync.vehicle_health;
            }
        }
        if (event.passenger_movement) {
            const auto& sync = *event.passenger_movement;
            const auto& p = sync.position;
            const auto seat = sync.drive_by_seat_weapon & 0x3u;
            if (local_spawned_ && sync.player_id == files_.world().local_player_id()) {
                apply_server_health(sync.health);
                apply_server_armour(sync.armour);
            } else {
                files_.world().set_remote_vehicle(sync.player_id, sync.vehicle_id, seat ? seat : 255);
                files_.world().move_remote_player(sync.player_id, {p[0], p[1], p[2]}, 0.0f);
            }
        }
        return event.kind;
    }
    void disconnect_samp() noexcept {
        if (mta_ || companion_) return;
        cancel_resource_downloads();
        network_->disconnect();
        connecting_ = false;
        connection_error_ = false;
        spawn_error_ = false;
        chat_.clear();
        clear_samp_world();
    }
    void cancel_resource_downloads() noexcept {
        std::lock_guard<std::mutex> lock(resource_mutex_);
        if (resource_transport_) for (const auto token : pending_resources_) resource_transport_->cancel(token);
        pending_resources_.clear(); pending_urls_.clear(); completed_resources_.clear();
        ++resource_generation_;
    }
    void set_resource_transport(ResourceTransport* transport) noexcept { std::lock_guard<std::mutex> lock(resource_mutex_); resource_transport_ = transport; ++resource_generation_; pending_resources_.clear(); pending_urls_.clear(); completed_resources_.clear(); }
    void resource_result(std::uint64_t generation, std::uint64_t token, ResourceResult result) {
        std::lock_guard<std::mutex> lock(resource_mutex_);
        if (token == 0 || generation != resource_generation_ || !resource_transport_ || !result.ok) return;
        pending_resources_.erase(token);
        completed_resources_.push_back({token, std::move(result)});
    }
    void resource_result(std::uint64_t token, ResourceResult result) {
        resource_result(resource_generation_, token, std::move(result));
    }
    bool request_resource(ResourceRequest request) {
        if (!resource_transport_ || request.url.empty() || request.url.size() > 2048) return false;
        std::lock_guard<std::mutex> lock(resource_mutex_);
        const auto request_key = request.url + "#" + std::to_string(request.checksum);
        if (!pending_urls_.insert(request_key).second) return false;
        const auto generation = resource_generation_;
        const auto model_id = request.model_id;
        const auto model_type = request.model_type;
        const auto file_type = request.file_type;
        const auto expected_checksum = request.checksum;
        const auto expected_size = request.expected_size;
        auto token = std::make_shared<std::uint64_t>(0);
        const auto id = resource_transport_->fetch(std::move(request), [this,generation,request_key,token,model_id,model_type,file_type,expected_checksum,expected_size](ResourceResult result) {
            std::lock_guard<std::mutex> lock(resource_mutex_);
            if (generation != resource_generation_) return;
            pending_urls_.erase(request_key);
            pending_resources_.erase(*token);
            if (result.ok) completed_resources_.push_back({*token, std::move(result), model_id, model_type, file_type, expected_checksum, expected_size});
        });
        *token = id;
        if (!id) pending_urls_.erase(request_key);
        else pending_resources_.insert(id);
        return id != 0;
    }
    std::deque<ResourceResult> take_resource_results() {
        std::deque<ResourceResult> out;
        std::lock_guard<std::mutex> lock(resource_mutex_);
        while (!completed_resources_.empty()) {
            auto item = std::move(completed_resources_.front());
            if (item.expected_checksum && item.result.checksum == 0) item.result.checksum = item.expected_checksum;
            if (item.expected_size && item.result.size == 0) item.result.size = item.expected_size;
            item.result.model_id = item.model_id;
            item.result.model_type = item.model_type;
            item.result.file_type = item.file_type;
            out.push_back(std::move(item.result));
            completed_resources_.pop_front();
        }
        return out;
    }
    // Verifies and atomically installs completed files on the gameplay thread.
    // The returned paths are stable cache paths and may be passed to model loaders.
    std::size_t install_resource_results(const std::string& cache_dir) {
        if (cache_dir.empty()) return 0;
        std::filesystem::create_directories(cache_dir);
        std::size_t installed = 0;
        for (auto result : take_resource_results()) {
            try {
                const auto source = std::filesystem::path(result.path);
                if (!std::filesystem::is_regular_file(source)) continue;
                const auto size = std::filesystem::file_size(source);
                if (size == 0 || (result.size && size != result.size)) continue;
                std::ifstream input(source, std::ios::binary);
                std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
                input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
                if (!input || (result.checksum && resource_crc32(bytes.data(), bytes.size()) != result.checksum)) continue;
                auto dst = std::filesystem::path(cache_dir) / source.filename();
                if (result.model_id > 0 && (source.extension() == ".dff" || source.extension() == ".txd"))
                    dst = std::filesystem::path(cache_dir) / (std::to_string(result.model_id) + source.extension().string());
                const auto part = dst.string() + ".part";
                std::filesystem::copy_file(source, part, std::filesystem::copy_options::overwrite_existing);
                std::filesystem::rename(part, dst);
                if (result.model_id > 0 && (source.extension() == ".dff" || source.extension() == ".txd"))
                    activated_models_[result.model_id] = result.model_type;
                if (result.model_id > 0 && (result.file_type == 0 || result.file_type == 1)) {
                    auto& mask = model_file_mask_[result.model_id];
                    mask = static_cast<std::uint8_t>(mask | (result.file_type == 0 ? 1u : 2u));
                    if (mask == 3u) {
                        // RPC 185 is sent only after both validated files have
                        // reached the atomic cache.  This keeps the server's
                        // model lifecycle authoritative and avoids advertising
                        // partially installed models.
                        (void)network_->send_model_download_completed();
                    }
                }
                ++installed;
            } catch (const std::filesystem::filesystem_error&) { }
        }
        for(auto it=activated_models_.begin();it!=activated_models_.end();) {
            const auto model=it->first;const auto type=it->second;
            if(model_file_mask_[model]!=3u) {++it;continue;}
            if(type==1) (void)load_cached_character(model,cache_dir);
            else (void)load_cached_object_model(model,cache_dir);
            // A completed pair is attempted once, not re-decoded every HUD poll.
            it=activated_models_.erase(it);
        }
        return installed;
    }
    bool load_cached_character(const std::string& cache_dir) {
        return load_cached_character(0, cache_dir);
    }
    static std::filesystem::path cached_character_path(std::int32_t model_id, const std::string& cache_dir, const char* extension) {
        const auto stem = model_id > 0 ? std::to_string(model_id) : std::string("character");
        return std::filesystem::path(cache_dir) / (stem + extension);
    }
    // Character resources are keyed by model ID so distinct 0.3DL skins do
    // not overwrite one another. ID zero retains the legacy character.dff
    // fallback used by older servers.
    bool load_cached_character(std::int32_t model_id, const std::string& cache_dir) {
        try {
            const auto dff = cached_character_path(model_id, cache_dir, ".dff");
            const auto txd = cached_character_path(model_id, cache_dir, ".txd");
            if (!std::filesystem::is_regular_file(dff) || !std::filesystem::is_regular_file(txd)) return false;
            if(model_id>0) return files_.load_custom_character(static_cast<std::uint32_t>(model_id),dff.string(),txd.string());
            files_.load_character(dff.string(), txd.string());
            return true;
        } catch (const std::runtime_error&) { return false; }
    }
private:
    bool starter_vehicle_=false;
    struct ModelResource { std::int32_t model_id; std::uint8_t model_type; std::uint8_t file_type; std::uint32_t expected_size; };
    struct CompletedResource { std::uint64_t token; ResourceResult result; std::int32_t model_id=0; std::uint8_t model_type=0; std::uint8_t file_type=0; std::uint32_t expected_checksum=0; std::uint32_t expected_size=0; };
    void clear_samp_world() {
        dialog_.reset();
        textdraws_.clear();
        text_labels_.clear();
        input_.reset();
        files_.world().reset_interactions();
        network_objects_.clear();
        standard_model_attempted_.clear();
        collected_pickups_.clear();
        files_.world().clear_remote_players();
        files_.world().clear_network_vehicles();
        files_.world().set_controllable(true);
        files_.world().set_special_action(0);
        files_.world().set_local_player_id(0);
        files_.world().set_local_skin(0, 0);
        files_.world().set_local_velocity({0,0,0});
        files_.world().clear_camera_attachment();
        announced_vehicle_.reset();
        vehicle_health_.clear();
        pending_model_request_.reset();
        model_resources_.clear();
        activated_models_.clear();
        files_.world().clear_custom_characters();
        model_file_mask_.clear();
        next_foot_sync_ = {};
        pending_samp_keys_=0;
        local_health_ = 100;
        local_armour_ = 0;
        local_dead_ = false;
        local_spawned_ = false;
    }
    ResourceTransport* resource_transport_ = nullptr;
    std::uint64_t resource_generation_ = 1;
    std::unordered_set<std::uint64_t> pending_resources_;
    std::unordered_set<std::string> pending_urls_;
    std::mutex resource_mutex_;
    std::deque<CompletedResource> completed_resources_;
    std::optional<SampModelRequest> pending_model_request_;
    std::unordered_map<std::uint32_t, ModelResource> model_resources_;
    std::map<std::int32_t, std::uint8_t> activated_models_;
    std::map<std::int32_t, std::uint8_t> model_file_mask_;
    std::uint8_t local_health_ = 100, local_armour_ = 0;
    std::uint32_t local_money_ = 0;
    bool local_dead_ = false;
    bool local_spawned_ = false;
    std::array<double,3> camera_position_{0,0,3};
    std::array<double,3> camera_target_{0,0,0};
    std::unordered_map<std::uint16_t, SampObjectUpdate> network_objects_;
    std::unordered_set<std::int32_t> collected_pickups_;
    std::unordered_set<std::int32_t> standard_model_attempted_;

    void apply_vehicle_rpc(const SampRpcMessage& rpc) {
        SampVehicleStream stream;
        auto& world = files_.world();
        if (decode_samp_vehicle_stream(rpc, stream)) {
            if (vehicle_health_.size() >= 256 && !vehicle_health_.count(stream.id)) return;
            try {
                constexpr double radians_per_degree = 0.017453292519943295;
                VehicleState state;
                state.position=stream.position; state.yaw=stream.heading*radians_per_degree;
                state.colour1=stream.colour1; state.colour2=stream.colour2; state.paintjob=stream.paintjob;
                state.door_damage=stream.door_damage; state.panel_damage=stream.panel_damage;
                state.light_damage=stream.light_damage; state.tyre_damage=stream.tyre_damage;
                state.siren=stream.siren; state.body_colour1=stream.body_colour1; state.body_colour2=stream.body_colour2;
                state.speed=0;
                if (!files_.world().update_network_vehicle_visuals(stream.id, state))
                    files_.stream_vehicle(stream.id, static_cast<int>(stream.model), state);
                vehicle_health_[stream.id] = stream.health;
            } catch (const std::runtime_error&) {
                vehicle_health_.erase(stream.id);
            }
        }
        std::uint16_t health_id = 0;
        float health = 0;
        if (decode_samp_vehicle_health(rpc, health_id, health)) {
            const auto found = vehicle_health_.find(health_id);
            if (found != vehicle_health_.end()) found->second = health;
        }
        if (rpc.id == 165 && rpc.payload.size() == 2) {
            const auto id = static_cast<std::uint16_t>(rpc.payload[0] | (rpc.payload[1] << 8));
            world.remove_network_vehicle(id);
            vehicle_health_.erase(id);
            if (announced_vehicle_ == id) announced_vehicle_.reset();
        }
        if (rpc.id == 26 && rpc.payload.size() == 5) {
            const auto player = static_cast<std::uint16_t>(rpc.payload[0] | (rpc.payload[1] << 8));
            const auto id = static_cast<std::uint16_t>(rpc.payload[2] | (rpc.payload[3] << 8));
            world.remote_entering(player, id);
        }
        if (rpc.id == 154 && rpc.payload.size() == 4) {
            const auto player = static_cast<std::uint16_t>(rpc.payload[0] | (rpc.payload[1] << 8));
            world.set_remote_vehicle(player, std::nullopt);
        }
        if (rpc.id == 70 && rpc.payload.size() == 3 && rpc.payload[2] == 0) {
            const auto id = static_cast<std::uint16_t>(rpc.payload[0] | (rpc.payload[1] << 8));
            if (vehicle_health_.count(id)) {
                world.set_driver_vehicle(id);
                announced_vehicle_ = id;
            }
        }
        if (rpc.id == 71 && rpc.payload.empty()) {
            world.set_driver_vehicle(std::nullopt);
            announced_vehicle_.reset();
        }
    }

    void finish_samp_connection() {
        if (!pending_samp_.valid() ||
            pending_samp_.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return;
        try {
            auto session = pending_samp_.get();
            if (connecting_) {
                connection_error_ = !session;
                if(session) {
                    network_=std::move(session);
                    if(background_samp_)network_->start_background_pump();
                }
            }
        } catch (const std::exception&) {
            if (connecting_) connection_error_ = true;
        }
        connecting_ = false;
    }

    static std::uint64_t monotonic_ms() {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
    }
    GameplayFiles files_;
    std::unique_ptr<MtaGameplay> mta_;
    std::unique_ptr<MtaCompanionGameplay> companion_;
    MobileInput input_;
    bool background_samp_=false;
    std::unique_ptr<SampClientSession> network_ = std::make_unique<SampClientSession>();
    std::future<std::unique_ptr<SampClientSession>> pending_samp_;
    std::deque<std::string> chat_;
    std::optional<SampDialog> dialog_;
    std::deque<SampTextDraw> textdraws_;
    std::unordered_map<std::uint16_t, SampTextLabel> text_labels_;
    std::optional<VehiclePool::Id> announced_vehicle_;
    std::map<VehiclePool::Id, float> vehicle_health_;
    bool multiplayer_ = false;
    std::string game_directory_;
    std::unordered_set<std::uint32_t> stock_skin_attempted_;
    DiagnosticLog diagnostics_;
    bool connecting_ = false;
    bool connection_error_ = false;
    bool spawn_error_ = false;
    std::chrono::steady_clock::time_point next_foot_sync_{};
    std::uint16_t pending_samp_keys_=0;
    AudioPlayback audio_;
    bool suspended_ = false;
};
}
