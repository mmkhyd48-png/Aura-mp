#pragma once
#include "aura/gameplay.hpp"
#include "aura/character_render.hpp"
#include "aura/animated_character.hpp"
#include <optional>
#include "aura/vehicle_pool.hpp"
#include "aura/environment.hpp"
#include "PathNodes.h"
#include "PopCycle.h"
#include "aura/traffic.hpp"
#include <map>

namespace aura {
struct MinimapMarker { double x=0, y=0, heading=0; std::uint8_t type=0; std::uint32_t colour=0xffffffffu; };
struct GameplayCheckpoint { bool active=false, race=false; std::array<double,3> position{}; std::array<double,3> size{}; std::uint32_t colour=0; };
struct GameplayMapIcon { std::uint8_t id=0, type=0; std::array<double,3> position{}; std::uint32_t colour=0; bool active=false; };
struct GameplayPlayerAttachment { std::uint16_t player_id=0; std::uint32_t index=0, model=0, bone=0; std::array<float,3> offset{}, rotation{}, scale{1,1,1}; std::uint32_t colour1=0, colour2=0; };
struct GameplayPickup { std::int32_t id=0, model=0, type=0; std::array<double,3> position{}; };
struct GameplayCameraOverride { PreviewCamera current{}, target{}; double blend=1.0; bool active=false; };
enum class CameraAttachment : std::uint8_t { none, object, player, vehicle };
struct GameplayWorldLimits {
    double radius = 150;
    std::size_t objects = 64;
    std::size_t loads = 8;
    std::size_t bytes = 96 * 1024 * 1024;
};
enum class GraphicsQuality : std::uint8_t { low, medium, high, custom };
struct GraphicsSettings {
    GraphicsQuality quality = GraphicsQuality::medium;
    double render_scale = 1.0;
    double draw_distance = 150.0;
    unsigned target_fps = 60;
};

// Graphics quality changes streaming limits, not authoritative collision or
// the network simulation. Keep the original balanced limits as the default;
// higher detail is opt-in because it needs more physical device memory.
inline GameplayWorldLimits graphics_streaming_limits(GraphicsQuality quality, double distance,
                                                    GameplayWorldLimits previous) {
    previous.radius = distance;
    switch (quality) {
        case GraphicsQuality::low: previous.objects=48; previous.loads=6; previous.bytes=64u*1024u*1024u;break;
        case GraphicsQuality::medium: previous.objects=64; previous.loads=8; previous.bytes=96u*1024u*1024u;break;
        case GraphicsQuality::high: previous.objects=256; previous.loads=16; previous.bytes=256u*1024u*1024u;break;
        case GraphicsQuality::custom:break;
    }
    return previous;
}

// Owns the placement list and collision snapshot. Archive streams and indexes
// must outlive the session. Call from a single host/render thread.
class GameplayWorld {
public:
    void set_graphics_settings(GraphicsSettings settings) {
        if (!std::isfinite(settings.render_scale) || settings.render_scale < .5 || settings.render_scale > 1.0 ||
            !std::isfinite(settings.draw_distance) || settings.draw_distance < 32 || settings.draw_distance > 1000 ||
            (settings.target_fps != 30 && settings.target_fps != 60)) throw std::invalid_argument("Invalid graphics settings");
        if (settings.quality != GraphicsQuality::custom) {
            const double scale = settings.quality == GraphicsQuality::low ? .65 : settings.quality == GraphicsQuality::medium ? .85 : 1.0;
            settings.render_scale = scale;
            settings.draw_distance = settings.quality == GraphicsQuality::low ? 90 : settings.quality == GraphicsQuality::medium ? 150 : 300;
        }
        graphics_ = settings; limits_ = graphics_streaming_limits(settings.quality, settings.draw_distance, limits_);
    }
    void set_environment_state(std::uint8_t time, std::uint8_t weather) noexcept { world_time_ = time; weather_ = weather; }
    std::uint8_t world_time() const noexcept { return world_time_; }
    std::uint8_t weather() const noexcept { return weather_; }
    void set_lighting(PreviewLighting lighting) noexcept { window_.set_lighting(lighting); }
    const GraphicsSettings& graphics_settings() const noexcept { return graphics_; }
    void trim_memory() noexcept { window_.trim_memory(); }
    struct NetworkObject { std::array<float,3> position{}, rotation{}; std::int32_t model=0; };
    struct NetworkObjectModel { rw::Mesh mesh; std::vector<rw::Texture> textures; };
    static constexpr double radians_per_degree=0.017453292519943295;
    void set_network_object(std::uint16_t id, std::int32_t model, std::array<float,3> position, std::array<float,3> rotation) {
        auto& previous=network_objects_[id];
        if (previous.model==model && (previous.position!=position || previous.rotation!=rotation))
            ground_.move_dynamic(id,previous.position,position,(double(rotation[2])-previous.rotation[2])*radians_per_degree);
        previous={position,rotation,model};
    }
    void remove_network_object(std::uint16_t id) { network_objects_.erase(id); ground_.remove_dynamic(id); }
    void set_network_object_model(std::int32_t model, rw::Mesh mesh, std::vector<rw::Texture> textures) { network_models_[model] = {std::move(mesh), std::move(textures)}; }
    bool append_dynamic_collision(std::uint16_t id, rw::Bytes col, const WorldObject& object) { return ground_.append_dynamic(id, col, object); }
    void remove_dynamic_collision(std::uint16_t id) { ground_.remove_dynamic(id); }
    void clear_dynamic_collision() { ground_.clear_dynamic(); }
    void bind_standard_network_model(std::int32_t model) {
        if (network_models_.count(model)) return;
        const auto* asset = window_.find_model_asset(model); if (!asset || asset->scene.atomics.empty()) return;
        const auto& atomic = asset->scene.atomics.front();
        if (atomic.mesh >= asset->scene.meshes.size()) return;
        network_models_[model] = {asset->scene.meshes[atomic.mesh], asset->textures};
    }
    struct RemotePlayer {
        std::uint16_t id = 0;
        std::uint32_t skin = 0;
        std::uint32_t custom_skin = 0;
        std::array<double, 3> position{};
        std::array<double, 3> target{};
        float yaw = 0;
        float target_yaw = 0;
        std::array<double,3> velocity{};
        double target_age = 0;
        std::optional<VehiclePool::Id> vehicle;
        std::uint8_t passenger_seat = 0;
        double pose_time = 0;
        std::optional<bool> exiting_driver;
        std::uint16_t animation_id = 0;
        std::uint16_t animation_flags = 0;
        bool sprint_input = false;
        Locomotion locomotion() const {
            if (animation_id == 0) {
                if (target_age > 0.5 || std::hypot(velocity[0],velocity[1]) < 0.15)
                    return Locomotion::idle;
                return sprint_input ? Locomotion::sprint : Locomotion::walk;
            }
            if (animation_flags & 0x2) return Locomotion::swimming;
            if (animation_flags & 0x1) return Locomotion::airborne;
            return Locomotion::walk;
        }
    };
    GameplayWorld(std::vector<WorldObject> objects,
                  std::vector<WorldArchiveSource> archives,
                  TextureParents parents, GroundCollision ground,
                  WalkerState spawn, unsigned interior,
                  GameplayWorldLimits limits = {}, PreviewLighting lighting = {},
                  std::vector<float> water_surface = {})
        : objects_(std::move(objects)), ground_(std::move(ground)),
          controller_(spawn), window_(std::move(archives), std::move(parents)),
          interior_(interior), limits_(limits), water_surface_(std::move(water_surface)) {
        window_.set_lighting(lighting);
        controller_.set_water_level(water_height_for(spawn.feet));
        if (objects_.empty() || !limits_.objects || !limits_.loads || !limits_.bytes ||
            !std::isfinite(limits_.radius) || limits_.radius <= 0 ||
            !std::isfinite(spawn.vertical_speed) ||
            !std::all_of(spawn.feet.begin(), spawn.feet.end(),
                         [](double v){ return std::isfinite(v); }))
            throw std::runtime_error("Invalid gameplay world");
        refresh(controller_);
    }
    using CollisionLoader = std::function<GroundCollision(const std::vector<WorldObject>&,
        std::array<double,3>,unsigned)>;
    void set_collision_loader(CollisionLoader loader, std::array<double,3> initial_center) {
        collision_loader_ = std::move(loader);
        collision_center_ = initial_center;
        collision_interior_ = interior_;
    }
    void set_interior(unsigned interior) {
        if (interior > 255) throw std::invalid_argument("Invalid interior");
        if (interior_ == interior) return;
        interior_ = interior;
        transition_world();
        ensure_collision(controller_.walker().feet);
    }
    void teleport_local(std::array<double,3> position, bool find_ground = false) {
        if (!std::all_of(position.begin(), position.end(), [](double v){ return std::isfinite(v); })) return;
        ensure_collision(position);
        if (find_ground) if (const auto hit = ground_.trace(position[0], position[1], position[2] + 20, position[2] - 200)) position[2] = hit->height;
        controller_ = GameplayController({position, 0, true}, controller_.heading());
        vehicles_.reset_occupancy(); transition_from_.reset(); animation_time_ = 0;
    }
    void set_local_facing(double angle) noexcept { controller_.set_heading(angle); }
    void set_local_velocity(std::array<double,3> velocity) noexcept { if (std::all_of(velocity.begin(), velocity.end(), [](double v){return std::isfinite(v)&&std::abs(v)<1000;})) server_velocity_ = velocity; }
    // Clear only the local actor's occupancy and transient movement state.
    // Streamed vehicles, players and objects remain owned by the session.
    void reset_local_occupancy() noexcept {
        vehicles_.reset_occupancy();
        server_velocity_ = {0, 0, 0};
        transition_from_.reset();
        animation_time_ = 0;
        clear_camera_attachment();
    }
    void set_gravity(double gravity) noexcept { controller_.set_gravity(gravity); gravity_ = controller_.gravity(); }
    double gravity() const noexcept { return gravity_; }
    std::array<double,3> local_velocity() const noexcept { return server_velocity_; }
    void set_controllable(bool value) noexcept { controllable_ = value; }
    bool controllable() const noexcept { return controllable_; }
    void set_special_action(std::uint8_t action) noexcept { special_action_ = action; }
    std::uint8_t special_action() const noexcept { return special_action_; }
    void set_local_player_id(std::uint16_t id) noexcept { local_player_id_ = id; }
    std::uint16_t local_player_id() const noexcept { return local_player_id_; }
    void set_local_skin(std::uint32_t skin, std::uint32_t custom_skin = 0) noexcept { local_skin_ = skin; local_custom_skin_ = custom_skin; }
    std::pair<std::uint32_t,std::uint32_t> local_skin() const noexcept { return {local_skin_, local_custom_skin_}; }
    unsigned interior() const noexcept { return interior_; }
    void set_virtual_world(std::int32_t world) noexcept {
        if (virtual_world_ == world) return;
        virtual_world_ = world;
        transition_world();
    }
    void transition_world() noexcept {
        reset_interactions();
        clear_remote_players();
        clear_network_vehicles();
        inside_.fill(false);
    }
    std::int32_t virtual_world() const noexcept { return virtual_world_; }
    void set_checkpoint(GameplayCheckpoint cp) {
        if (!cp.active) return clear_checkpoint(cp.race);
        if (!std::all_of(cp.position.begin(),cp.position.end(),[](double v){return std::isfinite(v);}) ||
            !std::isfinite(cp.size[0]) || cp.size[0]<=0) throw std::invalid_argument("Invalid checkpoint");
        checkpoints_[cp.race]=cp;
        inside_[cp.race]=false;
    }
    void clear_checkpoint(bool race=false) noexcept { checkpoints_[race].reset(); inside_[race]=false; }
    std::optional<GameplayCheckpoint> checkpoint(bool race=false) const { return checkpoints_[race]; }
    void reset_interactions() {
        clear_checkpoint(); clear_checkpoint(true);
        pickups_.clear(); map_icons_.clear(); network_objects_.clear();
        vehicles_.reset_occupancy();
        clear_dynamic_collision(); clear_camera_attachment(); attachments_.clear();
    }
    std::array<double,3> interaction_position() const {
        if (auto id=driver_vehicle()) return vehicle(*id).position;
        return passenger_position().value_or(controller_.walker().feet);
    }
    void set_map_icon(GameplayMapIcon icon) { if (!icon.active) map_icons_.erase(icon.id); else if (map_icons_.size() < 100 || map_icons_.count(icon.id)) map_icons_[icon.id] = icon; }
    void remove_map_icon(std::uint8_t id) noexcept { map_icons_.erase(id); }
    const std::map<std::uint8_t,GameplayMapIcon>& map_icons() const noexcept { return map_icons_; }
    void set_pickup(GameplayPickup pickup) { if (pickup.id >= 0 && pickup.id < 4096) pickups_[pickup.id] = pickup; }
    void remove_pickup(std::int32_t id) noexcept { pickups_.erase(id); }
    const std::map<std::int32_t,GameplayPickup>& pickups() const noexcept { return pickups_; }
    std::optional<std::int32_t> pickup_at_player(double radius = 1.5) const {
        if (!std::isfinite(radius) || radius <= 0) return std::nullopt;
        const auto p = interaction_position();
        for (const auto& [id, pickup] : pickups_) if (std::hypot(pickup.position[0]-p[0], pickup.position[1]-p[1], pickup.position[2]-p[2]) <= radius) return id;
        return std::nullopt;
    }
    bool checkpoint_at_player(bool race=false) const {
        const auto& cp=checkpoints_[race];
        if (!cp) return false;
        const auto p=interaction_position();
        return std::hypot(cp->position[0]-p[0],cp->position[1]-p[1],cp->position[2]-p[2])<=cp->size[0];
    }
    std::optional<bool> checkpoint_transition(bool race) {
        const bool now=checkpoint_at_player(race);
        if (now==inside_[race]) return {};
        inside_[race]=now;
        return now;
    }

    void update(GameplayInput input, double seconds) {
        if (!controllable_) input = {};
        if (std::any_of(server_velocity_.begin(), server_velocity_.end(), [](double v){ return std::abs(v) > 1e-6; })) {
            auto p = controller_.walker().feet;
            for (unsigned i=0;i<3;++i) p[i] += server_velocity_[i] * seconds;
            teleport_local(p, false);
        }
        if(input.enter_exit)toggle_vehicle();
        if (camera_override_.active) {
            if (camera_attachment_ != CameraAttachment::none) {
                std::array<double,3> p{}; bool found=false;
                if (camera_attachment_ == CameraAttachment::object) { auto it=network_objects_.find(camera_attachment_id_); if (it!=network_objects_.end()) { p={it->second.position[0],it->second.position[1],it->second.position[2]}; found=true; } }
                else if (camera_attachment_ == CameraAttachment::player) { auto it=std::find_if(remote_players_.begin(),remote_players_.end(),[&](const RemotePlayer& r){return r.id==camera_attachment_id_;}); if (it!=remote_players_.end()) { p=it->position; found=true; } }
                else if (camera_attachment_ == CameraAttachment::vehicle) { auto it=vehicles_.vehicles().find(camera_attachment_id_); if (it!=vehicles_.vehicles().end()) { p=it->second.position; found=true; } }
                if (found) { camera_override_.target.eye={p[0]-6.0,p[1]-6.0,p[2]+3.0}; camera_override_.target.target={p[0],p[1],p[2]+1.0}; }
                else { camera_attachment_=CameraAttachment::none; camera_override_.active=false; }
            }
            const double camera_blend = std::min(1.0, std::max(0.0, seconds * 8.0));
            for (unsigned i=0;i<3;++i) { camera_override_.current.eye[i] += (camera_override_.target.eye[i]-camera_override_.current.eye[i])*camera_blend; camera_override_.current.target[i] += (camera_override_.target.target[i]-camera_override_.current.target[i])*camera_blend; }
            camera_override_.current.fov_degrees += (camera_override_.target.fov_degrees-camera_override_.current.fov_degrees)*camera_blend;
        }
        advance_remote_players(seconds, true);
        // Collision follows the local walker or driven vehicle; remote poses
        // remain authoritative and do not require distant static faces.
        ensure_collision(vehicles_.driver() ? vehicles_.vehicles().at(*vehicles_.driver()).position
                                            : controller_.walker().feet);
        // Remote targets advance even when the local observer is walking.
        vehicles_.update(ground_,{input.sprint?1.0:input.forward, (input.crouch||input.handbrake)?1.0:0.0,input.strafe},seconds);
        traffic_.update(seconds);
        // Keep population local even while driving. Multiplayer uses the
        // server_managed authority and never generates local actors.
        if (traffic_.authority() == TrafficSimulation::Authority::ambient &&
            paths_ && paths_->totalNodes() != 0 && interior_==0) {
            ambient_spawn_time_ += seconds;
            if (ambient_spawn_time_ >= 4.0) {
                ambient_spawn_time_ = 0;
                const auto center=interaction_position();
                traffic_.prune(center);
                if(traffic_.agents().size()<24){
                    const bool vehicle = (ambient_spawn_count_++ & 1u) != 0;
                    (void)traffic_.spawn(center, vehicle, vehicle ? 7.0f : 1.6f);
                }
            }
        }
        if(vehicles_.driver()) {
            if(std::isfinite(input.yaw_delta))vehicle_camera_yaw_=std::remainder(vehicle_camera_yaw_+input.yaw_delta,6.283185307179586);
            if(std::isfinite(input.pitch_delta))vehicle_camera_pitch_=std::clamp(vehicle_camera_pitch_+input.pitch_delta,-.25,.65);
            const auto& v=vehicles_.vehicles().at(*vehicles_.driver());
            refresh_position(v.position,seconds,false);
            return;
        }
        vehicle_camera_yaw_=vehicle_camera_pitch_=0;
        auto next = controller_;
        next.set_water_level(water_height_for(next.walker().feet));
        next.update(ground_, input, seconds);
        const bool changed=next.locomotion()!=controller_.locomotion();
        std::optional<rw::Mesh> outgoing;
        if(changed&&animated_)outgoing=animated_mesh();
        refresh(next,seconds,false);
        if(changed){
            transition_from_=std::move(outgoing);
            animation_time_=0;
            transition_duration_ = (next.locomotion()==Locomotion::swimming || next.locomotion()==Locomotion::airborne) ? 0.22 : 0.14;
        }else{
            animation_time_+=seconds;
            if(animation_time_>=transition_duration_)transition_from_.reset();
        }
        controller_ = next;
    }

    // The authorized companion's local pose is exact. Select a visual
    // locomotion clip from observed server displacement, never from input.
    void set_companion_pose(std::array<double,3> position,double heading,bool initial) {
        const auto previous=controller_.walker().feet;
        const double distance=std::hypot(position[0]-previous[0],position[1]-previous[1]);
        const auto state=(!initial&&distance>0.02&&distance<3.0)?Locomotion::walk:Locomotion::idle;
        if (!companion_locomotion_ || *companion_locomotion_!=state) {
            animation_time_=0;transition_from_.reset();
        }
        ensure_collision(position);
        controller_=GameplayController({position,0,true},heading);
        companion_locomotion_=state;companion_pose_age_=0;
    }
    void clear_companion_pose() noexcept {
        companion_locomotion_.reset();companion_pose_age_=0;animation_time_=0;transition_from_.reset();
    }
    Locomotion visual_locomotion() const noexcept {
        return companion_locomotion_.value_or(controller_.locomotion());
    }
    // Resource companion positions are authoritative and must not be moved by
    // the local walker, collision/vehicle simulation or extrapolation.
    void advance_companion_view(double seconds) {
        if (!std::isfinite(seconds) || seconds <= 0) return;
        const double step=std::min(seconds,0.1);
        advance_remote_players(step,false);
        companion_pose_age_+=step;
        if(companion_locomotion_&&*companion_locomotion_!=Locomotion::idle&&companion_pose_age_>0.5) {
            companion_locomotion_=Locomotion::idle;animation_time_=0;
        }
        animation_time_ += step;
        refresh(controller_,step,false);
    }

    bool spawn_local_player(std::array<double, 3> position, double heading) {
        ensure_collision(position);
        const auto hit = ground_.trace(position[0], position[1], position[2] + 1, position[2] - 10);
        if (!hit || hit->normal[2] < 0.65) {
            ensure_collision(controller_.walker().feet);
            return false;
        }
        position[2] = hit->height;
        GameplayController next({position, 0, true}, heading);
        next.set_water_level(water_height_for(position));
        refresh(next);
        vehicles_.reset_occupancy();
        inside_.fill(false);
        controller_ = next;
        animation_time_ = 0;
        transition_from_.reset();
        return true;
    }

    VehicleState nearby_vehicle_spawn() const {
        const auto& p=controller_.walker().feet;
        for(double angle:{0.0,1.57079632679,3.14159265359,-1.57079632679}){
            const double yaw=controller_.heading()+angle;
            const double x=p[0]+2.5*std::cos(yaw),y=p[1]+2.5*std::sin(yaw);
            const auto floor=ground_.trace(x,y,p[2]+1,p[2]-2);
            if(floor&&floor->normal[2]>=0.65)return {{x,y,floor->height},yaw,0};
        }
        throw std::runtime_error("No nearby vehicle spawn ground");
    }
    void spawn_vehicle(VehiclePool::Id id,VehicleState state,rw::Mesh mesh,std::vector<rw::Texture> textures,
                       bool network = false) {
        if (!mesh.triangles.empty())
            (void)character_preview(mesh,textures,state.position,state.yaw,controller_.camera());
        vehicles_.spawn(id,state);
        try { vehicle_models_.emplace(id,VehicleModel{std::move(mesh),std::move(textures),network}); }
        catch(...) { vehicles_.remove(id); throw; }
    }
    void replace_network_vehicle(VehiclePool::Id id, VehicleState state, rw::Mesh mesh, std::vector<rw::Texture> textures) {
        auto it = vehicle_models_.find(id);
        if (it == vehicle_models_.end() || !it->second.network) { spawn_vehicle(id, std::move(state), std::move(mesh), std::move(textures), true); return; }
        auto vit = vehicles_.vehicles_mutable().find(id);
        if (vit != vehicles_.vehicles_mutable().end()) {
            state.target_position = state.position; state.target_yaw = state.yaw;
            vit->second = state;
        }
        it->second = VehicleModel{std::move(mesh), std::move(textures), true};
    }
    void remove_network_vehicle(VehiclePool::Id id) {
        const auto found = vehicle_models_.find(id);
        if (found == vehicle_models_.end() || !found->second.network) return;
        vehicles_.forget(id);
        vehicle_models_.erase(found);
        for (auto& player : remote_players_)
            if (player.vehicle == id) { player.vehicle.reset(); player.passenger_seat = 0; }
    }
    void clear_network_vehicles() {
        for (auto& player : remote_players_) {
            player.vehicle.reset();
            player.passenger_seat = 0;
        }
        for (auto it = vehicle_models_.begin(); it != vehicle_models_.end();) {
            if (!it->second.network) { ++it; continue; }
            vehicles_.forget(it->first);
            it = vehicle_models_.erase(it);
        }
    }
    void move_network_vehicle(VehiclePool::Id id, std::array<double, 3> position, double heading) {
        const auto found = vehicle_models_.find(id);
        if (found != vehicle_models_.end() && found->second.network)
            vehicles_.set_remote_pose(id, position, heading);
    }
    // Explicit server SetVehiclePos is authoritative, including for our
    // locally driven car. Remote periodic sync still uses interpolation.
    bool set_network_vehicle_position(VehiclePool::Id id,std::array<double,3> position) {
        const auto model=vehicle_models_.find(id);
        auto it=vehicles_.vehicles_mutable().find(id);
        if(model==vehicle_models_.end()||!model->second.network||it==vehicles_.vehicles_mutable().end()||
           !std::all_of(position.begin(),position.end(),[](double v){return std::isfinite(v);}))return false;
        auto& v=it->second;
        v.position=v.target_position=position;v.target_age=0;v.speed=0;
        v.open_sa_physics.reset();
        return true;
    }
    bool update_network_vehicle_visuals(VehiclePool::Id id, const VehicleState& state) {
        auto found = vehicles_.vehicles_mutable().find(id);
        if (found == vehicles_.vehicles_mutable().end()) return false;
        // Keep authoritative pose/physics, replacing only server visual state.
        auto& current = found->second;
        current.colour1 = state.colour1; current.colour2 = state.colour2;
        current.body_colour1 = state.body_colour1; current.body_colour2 = state.body_colour2;
        current.paintjob = state.paintjob; current.door_damage = state.door_damage;
        current.panel_damage = state.panel_damage; current.light_damage = state.light_damage;
        current.tyre_damage = state.tyre_damage; current.siren = state.siren;
        return true;
    }
    bool set_network_vehicle_angle(VehiclePool::Id id, double angle) noexcept { auto it=vehicles_.vehicles_mutable().find(id); if(it==vehicles_.vehicles_mutable().end()||!std::isfinite(angle)) return false; it->second.yaw=std::remainder(angle,6.283185307179586); it->second.target_yaw=it->second.yaw; it->second.open_sa_physics.reset(); return true; }
    bool set_network_vehicle_velocity(VehiclePool::Id id, std::array<double,3> velocity) noexcept { auto it=vehicles_.vehicles_mutable().find(id); if(it==vehicles_.vehicles_mutable().end()) return false; it->second.speed=std::hypot(velocity[0],velocity[1]); return true; }
    bool set_network_vehicle_damage(VehiclePool::Id id, std::uint32_t door, std::uint32_t panel, std::uint8_t lights, std::uint8_t tyres) noexcept { auto it=vehicles_.vehicles_mutable().find(id); if(it==vehicles_.vehicles_mutable().end()) return false; it->second.door_damage=door; it->second.panel_damage=panel; it->second.light_damage=lights; it->second.tyre_damage=tyres; return true; }
    std::optional<VehiclePool::Id> driver_vehicle() const { return vehicles_.driver(); }
    const VehicleState& vehicle(VehiclePool::Id id) const { return vehicles_.vehicles().at(id); }
    bool has_vehicle(VehiclePool::Id id) const noexcept { return vehicles_.vehicles().count(id) != 0; }
    void set_driver_vehicle(std::optional<VehiclePool::Id> id) {
        vehicles_.select_driver(id);
    }
    bool toggle_vehicle() {
        if(vehicles_.driver()){
            auto exit=vehicles_.exit(ground_);
            if(!exit)return false;
            controller_=GameplayController(*exit);
            animation_time_=0;transition_from_.reset();
            return true;
        }
        return controller_.walker().grounded && vehicles_.enter(controller_.walker().feet,
            [this](VehiclePool::Id id) {
                return std::none_of(remote_players_.begin(), remote_players_.end(),
                                    [id](const RemotePlayer& player) { return player.vehicle == id; });
            });
    }
    bool driving() const {return vehicles_.driver().has_value();}
    bool passenger() const { return vehicles_.passenger().has_value(); }
    std::optional<VehiclePool::Id> passenger_vehicle() const { return vehicles_.passenger(); }
    std::uint8_t passenger_seat() const { return vehicles_.passenger_seat(); }
    std::optional<std::array<double,3>> passenger_position() const { return vehicles_.passenger_position(); }
    bool toggle_passenger() {
        if (vehicles_.passenger()) { vehicles_.exit_passenger(); return true; }
        return controller_.walker().grounded && vehicles_.enter_passenger(controller_.walker().feet);
    }
    PreviewCamera camera() const {
        if (camera_override_.active) return camera_override_.current;
        auto result=controller_.camera();
        if(driving()){
            const auto& v=vehicles_.vehicles().at(*vehicles_.driver());
            const auto& p=v.position;
            const auto yaw=v.yaw+vehicle_camera_yaw_;
            result={{p[0]-7*std::cos(yaw),p[1]-7*std::sin(yaw),p[2]+3.5+7*std::tan(vehicle_camera_pitch_)},{p[0],p[1],p[2]+1}};
        }
        // Match the deliberately bounded far-LOD streaming range; preserve
        // server-authoritative override cameras above.
        result.far_plane=std::clamp(limits_.radius*3.45,500.0,1000.0);
        return result;
    }
    void set_camera_override(PreviewCamera camera, bool interpolate=true) { if (!std::isfinite(camera.fov_degrees) || camera.fov_degrees <= 1 || camera.fov_degrees >= 179) throw std::invalid_argument("Invalid camera"); if (!camera_override_.active || !interpolate) camera_override_.current = camera; camera_override_.target = camera; camera_override_.active = true; }
    void clear_camera_override() noexcept { camera_override_.active = false; }
    bool camera_override_active() const noexcept { return camera_override_.active; }
    void attach_camera_object(std::uint16_t id) { camera_attachment_=CameraAttachment::object; camera_attachment_id_=id; camera_override_.active=true; }
    void spectate_player(std::uint16_t id) { camera_attachment_=CameraAttachment::player; camera_attachment_id_=id; camera_override_.active=true; }
    void spectate_vehicle(std::uint16_t id) { camera_attachment_=CameraAttachment::vehicle; camera_attachment_id_=id; camera_override_.active=true; }
    void clear_camera_attachment() noexcept { camera_attachment_=CameraAttachment::none; camera_override_.active=false; }
    void set_character(rw::Mesh mesh,std::vector<rw::Texture> textures) {
        (void)pedestrian_preview(mesh,textures,controller_.walker().feet,controller_.heading(),controller_.camera());
        animated_.reset(); transition_from_.reset();
        character_=std::move(mesh); character_textures_=std::move(textures);
    }
    void set_animated_character(AnimatedCharacter character,std::vector<rw::Texture> textures) {
        (void)pedestrian_preview(character.sample_state(controller_.locomotion(),0),textures,controller_.walker().feet,controller_.heading(),controller_.camera());
        transition_from_.reset();
        animated_=std::move(character); character_.reset();
        character_textures_=std::move(textures); animation_time_=0;
    }
    struct CustomCharacter { rw::Mesh mesh; std::vector<rw::Texture> textures; std::size_t bytes=0; };
    bool set_custom_character(std::uint32_t id,rw::Mesh mesh,std::vector<rw::Texture> textures) {
        if(!id || id>1000000 || (!custom_characters_.count(id)&&custom_characters_.size()>=24))return false;
        std::size_t bytes=mesh.vertices.size()*sizeof(rw::Vertex)+mesh.triangles.size()*sizeof(rw::Triangle);
        for(const auto& texture:textures) {
            if(texture.rgba.size()>16*1024*1024 || bytes>16*1024*1024-texture.rgba.size())return false;
            bytes+=texture.rgba.size();
        }
        const auto old=custom_characters_.find(id);
        const std::size_t retained=custom_character_bytes_-(old==custom_characters_.end()?0:old->second.bytes);
        if(bytes>16*1024*1024 || retained>48*1024*1024-bytes)return false;
        (void)pedestrian_preview(mesh,textures,controller_.walker().feet,controller_.heading(),controller_.camera());
        custom_characters_.insert_or_assign(id,CustomCharacter{std::move(mesh),std::move(textures),bytes});
        custom_character_bytes_=retained+bytes;return true;
    }
    const CustomCharacter* custom_character(std::uint32_t id) const noexcept {
        const auto it=custom_characters_.find(id);
        return it==custom_characters_.end()?nullptr:&it->second;
    }
    void clear_custom_characters() noexcept { custom_characters_.clear();custom_character_bytes_=0; }
    struct StockCharacter { AnimatedCharacter character; std::vector<rw::Texture> textures; };
    bool has_stock_character(std::uint32_t id) const noexcept { return stock_characters_.count(id)!=0; }
    std::size_t stock_character_count() const noexcept { return stock_characters_.size(); }
    bool set_stock_animated_character(std::uint32_t id,AnimatedCharacter character,std::vector<rw::Texture> textures) {
        if (id==7 || id>311 || (!has_stock_character(id)&&stock_character_count()>=24)) return false;
        for(auto state:{Locomotion::idle,Locomotion::walk,Locomotion::sprint})
            (void)pedestrian_preview(character.sample_state(state,0.2),textures,controller_.walker().feet,
                controller_.heading(),controller_.camera());
        stock_characters_.insert_or_assign(id,StockCharacter{std::move(character),std::move(textures)});
        return true;
    }
    const StockCharacter* stock_character(std::uint32_t id,std::uint32_t custom) const noexcept {
        if(custom) return nullptr;
        const auto it=stock_characters_.find(id);
        return it==stock_characters_.end()?nullptr:&it->second;
    }
    void clear_character() { transition_from_.reset(); animated_.reset(); character_.reset(); character_textures_.clear(); animation_time_=0; }
    void apply_remote_player(std::uint16_t id, std::array<double,3> position, float yaw, std::uint32_t skin = 0, std::uint32_t custom_skin = 0) {
        if (!std::all_of(position.begin(), position.end(), [](double value){ return std::isfinite(value); }) ||
            !std::isfinite(yaw)) throw std::runtime_error("Invalid remote player state");
        auto found = std::find_if(remote_players_.begin(), remote_players_.end(),
            [id](const RemotePlayer& player){ return player.id == id; });
        if (found == remote_players_.end()) remote_players_.push_back({id,skin,custom_skin,position,position,yaw,yaw,{},0.0});
        else { found->skin = skin; found->custom_skin = custom_skin; for (unsigned axis=0;axis<3;++axis) found->velocity[axis]=position[axis]-found->target[axis]; found->target = position; found->target_yaw = yaw; found->target_age = 0; }
    }
    std::optional<std::pair<std::uint32_t,std::uint32_t>> remote_player_skin(std::uint16_t id) const {
        auto found = std::find_if(remote_players_.begin(), remote_players_.end(), [id](const RemotePlayer& p){ return p.id == id; });
        if (found == remote_players_.end()) return std::nullopt;
        return std::make_pair(found->skin, found->custom_skin);
    }
    bool set_remote_skin(std::uint16_t id, std::uint32_t skin, std::uint32_t custom_skin) noexcept {
        auto found = std::find_if(remote_players_.begin(), remote_players_.end(), [id](const RemotePlayer& p){ return p.id == id; });
        if (found == remote_players_.end()) return false;
        found->skin = skin; found->custom_skin = custom_skin; return true;
    }
    void move_remote_player(std::uint16_t id, std::array<double, 3> position, float yaw) {
        auto found = std::find_if(remote_players_.begin(), remote_players_.end(),
            [id](const RemotePlayer& player) { return player.id == id; });
        if (found != remote_players_.end()) {
            found->target = position;
            found->target_yaw = yaw;
            found->target_age = 0;
        }
    }
    // Network movement carries a physical velocity separately from the position target.
    void set_remote_motion(std::uint16_t id, std::array<double,3> velocity, bool sprint) {
        auto found = std::find_if(remote_players_.begin(), remote_players_.end(),
                                  [id](const RemotePlayer& p) { return p.id == id; });
        if (found == remote_players_.end() ||
            !std::all_of(velocity.begin(),velocity.end(),[](double v){return std::isfinite(v);})) return;
        found->velocity = velocity;
        found->sprint_input = sprint;
    }
    std::optional<RemotePlayer> remote_player_state(std::uint16_t id) const {
        auto found = std::find_if(remote_players_.begin(),remote_players_.end(),
                                  [id](const RemotePlayer& p){return p.id == id;});
        if (found == remote_players_.end()) return std::nullopt;
        return *found;
    }
    void set_remote_animation(std::uint16_t id, std::uint16_t animation, std::uint16_t flags) {
        auto found = std::find_if(remote_players_.begin(), remote_players_.end(),
                                  [id](const RemotePlayer& player) { return player.id == id; });
        if (found != remote_players_.end()) { found->animation_id = animation; found->animation_flags = flags; }
    }
    bool clear_remote_animation(std::uint16_t id) noexcept {
        auto found = std::find_if(remote_players_.begin(), remote_players_.end(), [id](const RemotePlayer& p){ return p.id == id; });
        if (found == remote_players_.end()) return false;
        found->animation_id = 0; found->animation_flags = 0; found->pose_time = 0; return true;
    }
    void set_player_attachment(GameplayPlayerAttachment attachment) { if (attachment.index < 10 && attachment.model) attachments_[{attachment.player_id, attachment.index}] = attachment; }
    void remove_player_attachment(std::uint16_t player, std::uint32_t index) noexcept { attachments_.erase({player,index}); }
    void clear_player_attachments(std::uint16_t player) noexcept { for (auto it=attachments_.begin(); it!=attachments_.end();) { if (it->first.first==player) it=attachments_.erase(it); else ++it; } }
    void set_remote_vehicle(std::uint16_t id, std::optional<VehiclePool::Id> vehicle, unsigned seat=0) {
        auto found = std::find_if(remote_players_.begin(), remote_players_.end(),
                                  [id](const RemotePlayer& player) { return player.id == id; });
        if (found != remote_players_.end()) {
            if (found->vehicle != vehicle || found->passenger_seat != seat) {
                found->pose_time=0;
                found->exiting_driver.reset();
                if (!vehicle && found->vehicle && found->passenger_seat<=3)
                    found->exiting_driver=found->passenger_seat==0;
            }
            found->vehicle = vehicle;
            found->passenger_seat = vehicle ? seat : 0;
        }
    }
    void remote_entering(std::uint16_t id, VehiclePool::Id vehicle) {
        for (auto& player : remote_players_) if (player.id == id && player.vehicle != vehicle)
            set_remote_vehicle(id,vehicle,255); // unknown until movement sync
    }
    void clear_remote_players() noexcept { remote_players_.clear(); }
    std::size_t remote_player_count() const noexcept { return remote_players_.size(); }
    void remove_remote_player(std::uint16_t id) {
        remote_players_.erase(std::remove_if(remote_players_.begin(), remote_players_.end(),
            [id](const RemotePlayer& player){ return player.id == id; }), remote_players_.end());
        clear_player_attachments(id);
    }
    PreviewScene frame() const {
        const auto camera = this->camera();
        auto result=window_.residents().empty() ? PreviewScene{} :
            window_.prepare_preview(objects_, &camera);
        result.water_vertices = project_water_surface(water_surface_, camera, result.lighting);
        if (!network_objects_.empty()) {
            if (result.textures.empty()) result.textures.push_back(rw::Texture{"__network_object",1,1,{255,255,255,255}});
            const auto texture = result.textures.size()-1;
            for (const auto& [id, object] : network_objects_) {
                const auto model = network_models_.find(object.model);
                if (model != network_models_.end() && !model->second.mesh.triangles.empty()) {
                    const std::array<double,3> position{object.position[0],object.position[1],object.position[2]};
                    append_character_preview(result, character_preview(model->second.mesh, model->second.textures, position, object.rotation[2]*radians_per_degree, camera));
                    continue;
                }
                const float x = static_cast<float>((object.position[0]-camera.eye[0]) / std::max(1.0, limits_.radius));
                const float y = static_cast<float>((object.position[1]-camera.eye[1]) / std::max(1.0, limits_.radius));
                const float z = 0.02f;
                result.batches.push_back({texture, {x-0.02f,y-0.02f,z,1,0,0,1,0, x+0.02f,y-0.02f,z,1,1,0,1,0, x,y+0.02f,z,1,.5f,1,1,0}});
            }
        }
        for(const auto& item:vehicles_.vehicles()) {
            const auto& v=item.second;
            if(std::hypot(v.position[0]-camera.eye[0],v.position[1]-camera.eye[1])>limits_.radius)continue;
            const auto& model=vehicle_models_.at(item.first);
            if (model.mesh.triangles.empty()) continue;
            append_character_preview(result,character_preview(model.mesh,model.textures,v.position,v.yaw,camera));
        }
        // Ambient vehicle agents reuse a resident vehicle mesh.  This keeps
        // traffic visible without introducing a second asset pipeline; when
        // no vehicle model is loaded, the agent remains simulation-only.
        const VehicleModel* ambient_vehicle_model = vehicle_models_.empty() ? nullptr : &vehicle_models_.begin()->second;
        if (ambient_vehicle_model && !ambient_vehicle_model->mesh.triangles.empty()) {
            for (const auto& agent : traffic_.agents()) {
                if (!agent.vehicle || std::hypot(agent.position[0]-camera.eye[0], agent.position[1]-camera.eye[1]) > limits_.radius) continue;
                append_character_preview(result, character_preview(
                    ambient_vehicle_model->mesh, ambient_vehicle_model->textures,
                    agent.position, agent.heading, camera));
            }
        }
        const auto* local_stock=stock_character(local_skin_,local_custom_skin_);
        const auto* local_custom=custom_character(local_custom_skin_);
        if (animated_ || character_ || local_stock || local_custom) {
            auto position=controller_.walker().feet;
            double yaw=controller_.heading();
            const auto id=driving()?driver_vehicle():passenger_vehicle();
            if (id) {
                const auto& v=vehicle(*id);
                position=VehiclePool::seat_position(v,driving()?0:passenger_seat()).value_or(v.position);
                yaw=v.yaw;
            }
            std::optional<rw::Mesh> pose;
            const auto* local_animation=local_custom?nullptr:(local_stock?&local_stock->character:(animated_?&*animated_:nullptr));
            // A standing fallback at a seat anchor makes the ped protrude
            // through the roof. Only show a seated actor if there is a real
            // compatible seated clip. Otherwise the car remains visible and
            // occupant rendering resumes normally after exit.
            const auto vehicle_model=id?vehicle_models_.find(*id):vehicle_models_.end();
            const bool visible_vehicle=vehicle_model!=vehicle_models_.end()&&!vehicle_model->second.mesh.triangles.empty();
            const bool draw_occupant=!id||!visible_vehicle||(local_animation&&local_animation->has_seated_action(driving()));
            if (local_animation && draw_occupant) {
                const auto t=vehicles_.transition_time();
                const auto locomotion_pose=[&]{
                    return local_stock ? local_animation->sample_state(visual_locomotion(),animation_time_) : animated_mesh();
                };
                if (id && vehicles_.transition()==VehiclePool::Transition::seated)
                    pose=local_animation->sample_action(driving()?AnimatedCharacter::Action::driver:AnimatedCharacter::Action::passenger,t);
                else if (id || vehicles_.transition()==VehiclePool::Transition::exiting)
                    pose=local_animation->vehicle_pose(driving() || vehicles_.exiting_driver(),bool(id),t,locomotion_pose());
                else pose=locomotion_pose();
            }
            if(draw_occupant){
                const auto& mesh=local_custom?local_custom->mesh:(pose?*pose:*character_);
                append_character_preview(result,pedestrian_preview(mesh,
                    local_custom?local_custom->textures:(local_stock?local_stock->textures:character_textures_),position,yaw,camera));
            }
        }
        std::map<std::pair<std::uint32_t,Locomotion>, rw::Mesh> remote_poses;
        for(const auto& remote : remote_players_) {
            std::optional<rw::Mesh> seated;
            auto position = remote.position;
            double yaw = remote.yaw;
            if (remote.vehicle) {
                const auto it = vehicles_.vehicles().find(*remote.vehicle);
                if (it == vehicles_.vehicles().end()) continue;
                const auto seat = VehiclePool::seat_position(it->second, remote.passenger_seat);
                if (!seat) continue;
                position = *seat;
                yaw = it->second.yaw;
            }
            if(std::hypot(position[0]-camera.eye[0],position[1]-camera.eye[1])>limits_.radius) continue;
            const auto* custom=custom_character(remote.custom_skin);
            const rw::Mesh* mesh = custom?&custom->mesh:(character_?&*character_:nullptr);
            const auto* stock=stock_character(remote.skin,remote.custom_skin);
            const auto* animation=custom?nullptr:(stock?&stock->character:(animated_?&*animated_:nullptr));
            if(remote.vehicle){
                const auto model=vehicle_models_.find(*remote.vehicle);
                if(model!=vehicle_models_.end()&&!model->second.mesh.triangles.empty()&&
                   (!animation||!animation->has_seated_action(remote.passenger_seat==0)))continue;
            }
            if (animation && remote.vehicle) {
                const bool driver=remote.passenger_seat==0;
                if (remote.pose_time<0.25)
                    seated=animation->vehicle_pose(driver,true,remote.pose_time,animation->sample_state(remote.locomotion(),0));
                else seated=animation->sample_action(driver?AnimatedCharacter::Action::driver:AnimatedCharacter::Action::passenger,remote.pose_time);
                mesh = &*seated;
            } else if (animation && remote.exiting_driver && remote.pose_time<0.25) {
                seated=animation->vehicle_pose(*remote.exiting_driver,false,remote.pose_time,
                    animation->sample_state(remote.locomotion(),animation_time_));
                mesh=&*seated;
            } else if (animation) {
                const auto state = remote.locomotion();
                const auto key=std::make_pair(stock?remote.skin:UINT32_MAX,state);
                if (!remote_poses.count(key))
                    remote_poses.emplace(key, animation->sample_state(state, animation_time_));
                mesh = &remote_poses.at(key);
            }
            if (mesh) append_character_preview(result, pedestrian_preview(
                *mesh, custom?custom->textures:(stock?stock->textures:character_textures_), position, yaw, camera));
        }
        // Ambient pedestrians use the same skinned character path as remote
        // players.  This keeps population rendering license-safe and ensures
        // animation state is shared with networked actors.
        if (animated_) {
            const auto ambient_mesh = animated_->sample_state(Locomotion::walk, animation_time_);
            for (const auto& agent : traffic_.agents()) {
                if (agent.vehicle) continue;
                if (std::hypot(agent.position[0]-camera.eye[0], agent.position[1]-camera.eye[1]) > limits_.radius) continue;
                append_character_preview(result, pedestrian_preview(
                    ambient_mesh, character_textures_, agent.position, agent.heading, camera));
            }
        }
        // Checkpoints and pickups use a bounded, renderer-neutral marker mesh;
        // model-backed pickup replacement can still be added through the
        // existing network object model registry without changing this path.
        if (checkpoints_[0] || checkpoints_[1] || !pickups_.empty()) {
            if (result.textures.empty()) result.textures.push_back(rw::Texture{"__gameplay_markers",1,1,{255,255,255,255}});
            const auto texture = result.textures.size()-1;
            auto marker = [&](double px, double py, double scale, float z) {
                const float x = static_cast<float>((px-camera.eye[0]) / std::max(1.0, limits_.radius));
                const float y = static_cast<float>((py-camera.eye[1]) / std::max(1.0, limits_.radius));
                const float s = static_cast<float>(std::clamp(scale / std::max(1.0, limits_.radius), 0.01, 0.15));
                result.batches.push_back({texture, {x-s,y-s,z,1,0,0,1,0, x+s,y-s,z,1,1,0,1,0, x,y+s,z,1,.5f,1,1,0}});
            };
            for (const auto& cp:checkpoints_) if (cp)
                marker(cp->position[0],cp->position[1],cp->size[0],cp->race?0.039f:0.04f);
            for (const auto& [id, pickup] : pickups_) {
                const auto* asset = window_.find_model_asset(pickup.model);
                if (asset && !asset->scene.atomics.empty() && asset->scene.atomics.front().mesh < asset->scene.meshes.size()) {
                    const auto& atomic = asset->scene.atomics.front();
                    append_character_preview(result, character_preview(asset->scene.meshes[atomic.mesh], asset->textures,
                        pickup.position, 0.0, camera));
                } else marker(pickup.position[0], pickup.position[1], 1.0, 0.035f);
            }
        }
        // Attachment models share the normal network model registry.  A
        // validated HAnim bone mapping is used when available by animation
        // hosts; this renderer-neutral fallback anchors to the actor origin
        // and applies the server transform without inventing bone IDs.
        for (const auto& [key, attachment] : attachments_) {
            std::array<double,3> parent{}; bool found = false; double parent_yaw = 0;
            if (key.first == local_player_id_) { parent = controller_.walker().feet; parent_yaw = controller_.heading(); found = true; }
            else {
                const auto player_id = key.first;
                const auto actor = std::find_if(remote_players_.begin(), remote_players_.end(), [player_id](const RemotePlayer& p){ return p.id == player_id; });
                if (actor != remote_players_.end()) { parent = actor->position; parent_yaw = actor->yaw; found = true; }
            }
            const auto model = network_models_.find(static_cast<std::int32_t>(attachment.model));
            if (!found || model == network_models_.end() || model->second.mesh.triangles.empty()) continue;
            auto mesh = model->second.mesh;
            const double c = std::cos(parent_yaw), s = std::sin(parent_yaw);
            for (auto& vertex : mesh.vertices) {
                auto p = vertex.position;
                p[0] *= attachment.scale[0]; p[1] *= attachment.scale[1]; p[2] *= attachment.scale[2];
                const double rz = attachment.rotation[2] * 0.017453292519943295;
                const double x = p[0] * std::cos(rz) - p[1] * std::sin(rz), y = p[0] * std::sin(rz) + p[1] * std::cos(rz);
                p[0] = x; p[1] = y;
                p[0] += parent[0] + c * attachment.offset[1] - s * attachment.offset[0];
                p[1] += parent[1] + s * attachment.offset[1] + c * attachment.offset[0];
                p[2] += parent[2] + attachment.offset[2];
                vertex.position = {static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])};
                if (attachment.colour1) {
                    vertex.color[0] = static_cast<std::uint8_t>(attachment.colour1 & 0xff);
                    vertex.color[1] = static_cast<std::uint8_t>((attachment.colour1 >> 8) & 0xff);
                    vertex.color[2] = static_cast<std::uint8_t>((attachment.colour1 >> 16) & 0xff);
                    vertex.color[3] = static_cast<std::uint8_t>((attachment.colour1 >> 24) & 0xff);
                }
            }
            append_character_preview(result, character_preview(mesh, model->second.textures, {0,0,0}, 0.0, camera));
        }
        return result;
    }
    const WalkerState& walker() const { return controller_.walker(); }
    double heading() const { return controller_.heading(); }
    Locomotion locomotion() const { return controller_.locomotion(); }
    std::size_t resident_count() const { return window_.residents().size(); }
    bool load_population(const std::string& paths, const std::string& popcycle,
                         const std::string& car_groups) {
        PathData candidate_paths;
        PopCycle candidate_population;
        if (!candidate_paths.load(paths) || !candidate_population.load(popcycle, car_groups)) return false;
        paths_ = std::move(candidate_paths);
        population_ = std::move(candidate_population);
        traffic_.set_paths(&*paths_);
        return true;
    }
    bool population_ready() const noexcept { return population_.has_value() && paths_.has_value(); }
    std::size_t traffic_node_count() const noexcept { return paths_ ? paths_->totalNodes() : 0; }
    int choose_traffic_group(int type, int hour, bool weekend, float random) const {
        return population_ ? population_->pickGroup(type, hour, weekend, random) : -1;
    }
    bool spawn_traffic(std::array<double,3> near, bool vehicle, float speed) {
        return traffic_.spawn(near, vehicle, speed);
    }
    void set_traffic_authority(TrafficSimulation::Authority authority) { traffic_.set_authority(authority); }
    TrafficSimulation::Authority traffic_authority() const { return traffic_.authority(); }
    const std::vector<TrafficAgent>& traffic_agents() const { return traffic_.agents(); }
    std::vector<std::array<float,2>> minimap_roads(std::array<double,3> center, double radius, std::size_t limit = 96) const {
        std::vector<std::array<float,2>> out;
        if (!paths_ || radius <= 0 || limit == 0) return out;
        for(const auto& area:paths_->areas)for(const auto& n:area.nodes){
            if(out.size()>=limit)return out;
            if(n.vehicle&&std::hypot(double(n.x)-center[0],double(n.y)-center[1])<=radius)
                out.push_back({n.x,n.y});
        }
        return out;
    }
    // Actual road links, not invented grid lines; positions are world space.
    std::vector<std::array<float,4>> minimap_road_segments(std::array<double,3> center,double radius,std::size_t limit=256) const {
        std::vector<std::array<float,4>> out;
        if(!paths_||radius<=0||limit==0)return out;
        const auto r2=radius*radius;
        auto near=[&](const PathNode& n){
            auto x=double(n.x)-center[0],y=double(n.y)-center[1];return x*x+y*y<=r2;
        };
        for(unsigned areaId=0;areaId<64;++areaId){
            const auto& area=paths_->areas[areaId];
            for(std::size_t i=0;i<area.nodes.size();++i){
                const auto& n=area.nodes[i];if(!n.vehicle||n.water||!near(n)||n.baseLinkId<0)continue;
                for(unsigned j=0;j<n.numLinks;++j){
                    auto link=static_cast<std::size_t>(n.baseLinkId)+j;if(link>=area.links.size())break;
                    auto addr=area.links[link];if(!addr.valid()||addr.area>=64||
                       addr.node>=paths_->areas[addr.area].nodes.size()||
                       (addr.area<areaId||(addr.area==areaId&&addr.node<=i)))continue;
                    const auto& to=paths_->areas[addr.area].nodes[addr.node];
                    if(!to.vehicle||to.water||std::hypot(double(to.x)-n.x,double(to.y)-n.y)>100)continue;
                    out.push_back({n.x,n.y,to.x,to.y});
                    if(out.size()>=limit)return out;
                }
            }
        }
        return out;
    }
    std::vector<MinimapMarker> minimap_markers(std::array<double,3> center, double radius, std::size_t limit = 32) const {
        std::vector<MinimapMarker> out;
        auto add = [&](double x,double y,double h,std::uint8_t type,std::uint32_t colour=0xffffffffu) { if (out.size()<limit && std::hypot(x-center[0],y-center[1])<=radius) out.push_back({x,y,h,type,colour}); };
        for (const auto& item : vehicles_.vehicles()) add(item.second.position[0], item.second.position[1], item.second.yaw, 1);
        for (const auto& p : remote_players_) add(p.position[0], p.position[1], p.yaw, 2);
        for (const auto& a : traffic_.agents()) add(a.position[0], a.position[1], a.heading, a.vehicle ? 1 : 2);
        for (const auto& [id, icon] : map_icons_) add(icon.position[0], icon.position[1], 0.0, static_cast<std::uint8_t>(16 + icon.type), icon.colour);
        return out;
    }
private:
    std::optional<double> water_height_for(const std::array<double,3>& position) const {
        std::optional<double> height;
        for(std::size_t i=0;i+14<water_surface_.size();i+=15) {
            const double ax=water_surface_[i], ay=water_surface_[i+1];
            const double bx=water_surface_[i+5], by=water_surface_[i+6];
            const double cx=water_surface_[i+10], cy=water_surface_[i+11];
            const auto denominator=(by-cy)*(ax-cx)+(cx-bx)*(ay-cy);
            if(std::abs(denominator)<1e-8)continue;
            const auto u=((by-cy)*(position[0]-cx)+(cx-bx)*(position[1]-cy))/denominator;
            const auto v=((cy-ay)*(position[0]-cx)+(ax-cx)*(position[1]-cy))/denominator;
            const auto w=1-u-v;
            if(u>=-1e-5&&v>=-1e-5&&w>=-1e-5) {
                const auto z=u*water_surface_[i+2]+v*water_surface_[i+7]+w*water_surface_[i+12];
                if(std::isfinite(z)&&(!height||z>*height))height=z;
            }
        }
        return height;
    }
    rw::Mesh animated_mesh() const {
        auto mesh=animated_->sample_state(visual_locomotion(),animation_time_);
        if(transition_from_)return AnimatedCharacter::blend(*transition_from_,std::move(mesh),animation_time_/transition_duration_);
        return mesh;
    }
    void advance_remote_players(double seconds, bool extrapolate) {
        const double blend = std::clamp(seconds * 12.0, 0.0, 1.0);
        for (auto& remote : remote_players_) {
            remote.pose_time += seconds;
            remote.target_age = std::min(2.0, remote.target_age + seconds);
            const double adaptive = std::clamp(seconds * (remote.target_age > 0.25 ? 8.0 : 12.0), 0.0, 1.0);
            for (unsigned axis = 0; axis < 3; ++axis) {
                remote.position[axis] += (remote.target[axis] - remote.position[axis]) * adaptive;
                const double horizon = std::min(0.20, remote.target_age);
                if (extrapolate && remote.target_age <= 0.25) remote.position[axis] += std::clamp(remote.velocity[axis], -30.0, 30.0) * seconds * horizon;
            }
            constexpr double tau = 6.283185307179586;
            const auto heading_delta = std::remainder(remote.target_yaw - remote.yaw, tau);
            remote.yaw = static_cast<float>(std::remainder(remote.yaw + heading_delta * blend, tau));
        }
    }
    void ensure_collision(std::array<double,3> center) {
        if (!collision_loader_) return;
        if (collision_interior_ == interior_ &&
            std::hypot(center[0]-collision_center_[0],center[1]-collision_center_[1]) < 100)
            return;
        auto replacement=collision_loader_(objects_,center,interior_);
        ground_.replace_static(std::move(replacement));
        collision_center_=center;
        collision_interior_=interior_;
    }
    void refresh(const GameplayController& controller,double seconds=0,bool force=true) {
        refresh_position(controller.walker().feet,seconds,force);
    }
    void refresh_position(const std::array<double,3>& p,double seconds,bool force) {
        refresh_elapsed_+=seconds;
        std::array<double,2> direction{};
        if(!camera_override_.active){
            const auto view=camera();
            direction={view.target[0]-view.eye[0],view.target[1]-view.eye[1]};
            const auto len=std::hypot(direction[0],direction[1]);
            if(len>0.001){direction[0]/=len;direction[1]/=len;}
        }
        // Streaming selection is independent of per-tick movement. Avoid
        // scanning tens of thousands of static placements on every 60 Hz
        // simulation update, but immediately refresh on a teleport, area or
        // graphics-distance change. The bounded cache warms at 10 Hz.
        if(!force && last_refresh_interior_==interior_ && last_refresh_radius_==limits_.radius &&
           std::hypot(p[0]-last_refresh_pos_[0],p[1]-last_refresh_pos_[1])<3.0 &&
           std::abs(p[2]-last_refresh_pos_[2])<3.0 &&
           std::hypot(direction[0]-last_refresh_direction_[0],direction[1]-last_refresh_direction_[1])<0.2 && refresh_elapsed_<0.1) return;
        window_.update(objects_,p,interior_,limits_.radius,
                       limits_.objects,limits_.loads,limits_.bytes,direction);
        last_refresh_direction_=direction;last_refresh_pos_=p;last_refresh_interior_=interior_;last_refresh_radius_=limits_.radius;
        refresh_elapsed_=0;
    }
    struct VehicleModel {rw::Mesh mesh;std::vector<rw::Texture> textures;bool network;};
    VehiclePool vehicles_;
    std::map<VehiclePool::Id,VehicleModel> vehicle_models_;
    std::map<std::uint16_t, NetworkObject> network_objects_;
    std::map<std::int32_t, NetworkObjectModel> network_models_;
    std::vector<WorldObject> objects_;
    GroundCollision ground_;
    CollisionLoader collision_loader_;
    std::array<double,3> collision_center_{};
    unsigned collision_interior_=0;
    GameplayController controller_;
    WorldWindow window_;
    unsigned interior_;
    bool controllable_ = true;
    std::uint8_t special_action_ = 0;
    std::uint16_t local_player_id_ = 0;
    std::uint32_t local_skin_ = 0, local_custom_skin_ = 0;
    std::array<double,3> server_velocity_{};
    double gravity_ = 9.81;
    std::uint8_t world_time_ = 12, weather_ = 0;
    std::int32_t virtual_world_ = 0;
    std::array<std::optional<GameplayCheckpoint>,2> checkpoints_;
    std::array<bool,2> inside_{};
    std::map<std::uint8_t,GameplayMapIcon> map_icons_;
    std::map<std::int32_t,GameplayPickup> pickups_;
    std::map<std::pair<std::uint16_t,std::uint32_t>,GameplayPlayerAttachment> attachments_;
    GameplayCameraOverride camera_override_;
    CameraAttachment camera_attachment_ = CameraAttachment::none;
    std::uint16_t camera_attachment_id_ = 0;
    GameplayWorldLimits limits_;
    GraphicsSettings graphics_{};
    std::optional<rw::Mesh> character_;
    std::optional<AnimatedCharacter> animated_;
    std::optional<Locomotion> companion_locomotion_;
    std::array<double,2> last_refresh_direction_{};
    std::array<double,3> last_refresh_pos_{};
    unsigned last_refresh_interior_=0;
    double last_refresh_radius_=0,refresh_elapsed_=0;
    double companion_pose_age_=0;
    double animation_time_=0;
    double transition_duration_=0.14;
    std::optional<rw::Mesh> transition_from_;
    std::vector<rw::Texture> character_textures_;
    std::map<std::uint32_t,StockCharacter> stock_characters_;
    std::map<std::uint32_t,CustomCharacter> custom_characters_;
    std::size_t custom_character_bytes_=0;
    std::vector<RemotePlayer> remote_players_;
    double vehicle_camera_yaw_=0,vehicle_camera_pitch_=0;
    std::optional<PathData> paths_;
    std::optional<PopCycle> population_;
    TrafficSimulation traffic_;
    std::vector<float> water_surface_;
    double ambient_spawn_time_ = 0;
    std::size_t ambient_spawn_count_ = 0;
};
}
