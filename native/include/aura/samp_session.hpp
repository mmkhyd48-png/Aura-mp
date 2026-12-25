#pragma once

#include "aura/samp_connection.hpp"
#include "aura/samp_legacy.hpp"
#include <deque>
#include "aura/samp_foot_sync.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include <chrono>
#include <utility>
#include <atomic>
#include <mutex>
#include <thread>

namespace aura {

struct SampRpcMessage {
    std::uint8_t id = 0;
    std::vector<std::uint8_t> payload;
    std::optional<std::size_t> payload_bits; // Exact length when supplied by the transport.
};

struct SampPlayerSpawn {
    std::uint16_t player_id = 0;
    std::array<double, 3> position{};
    float yaw = 0;
    std::uint8_t team = 0;
    std::uint32_t skin = 0;
    std::uint32_t custom_skin = 0;
};
struct SampVehicleStream {
    std::uint16_t id = 0;
    std::uint32_t model = 0;
    std::array<double, 3> position{};
    float heading = 0, health = 0;
    std::uint8_t colour1=0, colour2=0, interior=0, paintjob=0, light_damage=0, tyre_damage=0, siren=0;
    std::uint32_t door_damage=0, panel_damage=0, body_colour1=0, body_colour2=0;
};
struct SampModelRequest { std::uint32_t pool_id=0, dff_checksum=0, txd_checksum=0, dff_size=0, txd_size=0; std::int32_t count=0, virtual_world=0, base_id=0, new_id=0; std::uint8_t type=0, time_on=0, time_off=0; };
struct SampModelUrl { std::string url; std::uint8_t file_type=0; std::uint32_t checksum=0; };
struct SampObjectUpdate { std::uint16_t id=0; std::int32_t model=0; std::array<float,3> position{}; std::array<float,3> rotation{}; std::array<float,3> target_position{}; std::array<float,3> target_rotation{}; float draw_distance=0, move_speed=0; bool moving=false; };
struct SampCheckpointUpdate { bool race=false; std::uint8_t type=0; std::array<float,3> position{}, next_position{}; float size=0; };
struct SampPickupUpdate { std::int32_t id=0, model=0, type=0; std::array<float,3> position{}; };
struct SampMapIconUpdate { std::uint8_t id=0, type=0; std::array<float,3> position{}; std::uint32_t colour=0; };
struct SampCameraUpdate { std::array<float,3> position{}, target{}; std::uint8_t cut=0; std::int32_t time=0; bool position_set=false; };
struct SampPlayerStateUpdate { std::uint16_t player_id=0; std::array<float,3> position{}; std::uint32_t skin=0, custom_skin=0; bool custom=false; };
struct SampPlayerControlUpdate { bool controllable=false; };
struct SampPlayerSpecialActionUpdate { std::uint8_t action=0; };
struct SampPlayerAttachmentUpdate { std::uint16_t player_id=0; std::uint32_t index=0, model=0, bone=0; bool create=false; std::array<float,3> offset{}, rotation{}, scale{1,1,1}; std::uint32_t colour1=0, colour2=0; };
struct SampPlayerVelocityUpdate { std::array<float,3> velocity{}; };
struct SampVehicleStateUpdate { std::uint16_t vehicle_id=0; std::array<float,3> position{}, velocity{}; float angle=0; std::uint8_t velocity_type=0, light_damage=0, tyre_damage=0; std::uint32_t door_damage=0, panel_damage=0; };
bool decode_samp_interior(const SampRpcMessage& rpc, std::uint8_t& interior);
bool decode_samp_virtual_world(const SampRpcMessage& rpc, std::int32_t& world);
bool decode_samp_spectate_vehicle(const SampRpcMessage& rpc, std::uint16_t& vehicle, std::uint8_t& mode);
bool decode_samp_checkpoint(const SampRpcMessage& rpc, SampCheckpointUpdate& update);
bool decode_samp_pickup(const SampRpcMessage& rpc, SampPickupUpdate& update);
bool decode_samp_pickup_destroy(const SampRpcMessage& rpc, std::int32_t& id);
bool decode_samp_map_icon(const SampRpcMessage& rpc, SampMapIconUpdate& update);
bool decode_samp_map_icon_remove(const SampRpcMessage& rpc, std::uint8_t& id);
bool decode_samp_camera(const SampRpcMessage& rpc, SampCameraUpdate& update);
bool decode_samp_object(const SampRpcMessage& rpc, SampObjectUpdate& object);
bool decode_samp_object_id(const SampRpcMessage& rpc, std::uint16_t& id);
bool decode_samp_object_transform(const SampRpcMessage& rpc, std::uint16_t& id, std::array<float,3>& value);
bool decode_samp_object_move(const SampRpcMessage& rpc, SampObjectUpdate& object);
bool decode_samp_model_request(const SampRpcMessage& rpc, SampModelRequest& model);
bool decode_samp_model_url(const SampRpcMessage& rpc, SampModelUrl& model);
bool decode_samp_vehicle_stream(const SampRpcMessage& rpc, SampVehicleStream& vehicle);
bool decode_samp_vehicle_health(const SampRpcMessage& rpc, std::uint16_t& id, float& health);
bool decode_samp_player_position(const SampRpcMessage& rpc, SampPlayerStateUpdate& update);
bool decode_samp_player_skin(const SampRpcMessage& rpc, SampPlayerStateUpdate& update);
bool decode_samp_player_controllable(const SampRpcMessage& rpc, SampPlayerControlUpdate& update);
bool decode_samp_player_special_action(const SampRpcMessage& rpc, SampPlayerSpecialActionUpdate& update);
bool decode_samp_player_health(const SampRpcMessage& rpc, float& health);
bool decode_samp_player_armour(const SampRpcMessage& rpc, float& armour);
bool decode_samp_player_attachment(const SampRpcMessage& rpc, SampPlayerAttachmentUpdate& update);
bool decode_samp_player_facing(const SampRpcMessage& rpc, float& angle);
bool decode_samp_player_velocity(const SampRpcMessage& rpc, SampPlayerVelocityUpdate& update);
bool decode_samp_vehicle_position(const SampRpcMessage& rpc, SampVehicleStateUpdate& update);
bool decode_samp_vehicle_angle(const SampRpcMessage& rpc, SampVehicleStateUpdate& update);
bool decode_samp_vehicle_velocity(const SampRpcMessage& rpc, SampVehicleStateUpdate& update);
bool decode_samp_vehicle_damage(const SampRpcMessage& rpc, SampVehicleStateUpdate& update);

struct SampChatMessage { std::string text; std::uint32_t colour = 0; };

struct SampDialog {
    std::int16_t id = 0;
    std::uint8_t style = 0;
    std::string title, first_button, second_button, body;
};
struct SampDialogResponse {
    std::int16_t id = 0;
    std::uint8_t response = 0;
    std::int16_t list_item = -1;
    std::string text;
};
struct SampTextDraw {
    bool player = false;
    std::uint16_t id = 0;
    bool box = false, proportional = false, selectable = false;
    std::uint8_t alignment = 1, style = 1, shadow = 0, outline = 0;
    float letter_x = 0, letter_y = 0, text_x = 0, text_y = 0;
    float x = 0, y = 0, rotation_x = 0, rotation_y = 0, rotation_z = 0, zoom = 1;
    std::uint32_t letter_colour = 0, box_colour = 0, background_colour = 0;
    std::int16_t model = 0, colour1 = 0, colour2 = 0;
    std::string text;
};

// Server-visible label IDs share one wire namespace: 0-1023 global,
// 1024-2047 player-local. The original colour is RGBA.
struct SampTextLabel {
    std::uint16_t wire_id = 0;
    bool visible = false;
    std::uint32_t colour = 0;
    std::array<float,3> position{};
    float draw_distance = 0;
    bool line_of_sight = false;
    std::uint16_t attached_player = 0xffff, attached_vehicle = 0xffff;
    std::string text;
    bool player_label() const noexcept { return wire_id >= 1024; }
    std::uint16_t id() const noexcept { return player_label() ? wire_id - 1024 : wire_id; }
};
bool decode_samp_text_label(const SampRpcMessage& rpc, SampTextLabel& label);

enum class SampPlayState { disconnected, authenticating, selecting_class, requesting_spawn, playing, failed };

enum class SampPacketKind { ignored, connection_accepted, ack, nack, rpc, malformed, foot_sync, vehicle_sync, passenger_sync };

struct SampPacketEvent {
    SampPacketKind kind = SampPacketKind::ignored;
    std::uint32_t sequence = 0;
    SampRpcMessage rpc;
    std::optional<SampFootSync> movement;
    std::optional<SampVehicleSync> vehicle_movement;
    std::optional<SampPassengerSync> passenger_movement;
    std::optional<SampModelRequest> model_request;
    std::optional<SampModelUrl> model_url;
};

// Bounded connected RakNet framing used after SampConnection completes. This
// layer deliberately leaves game-specific RPC bodies to the caller.
class SampSessionCodec {
public:
    explicit SampSessionCodec(std::uint16_t mtu = 1492);
    std::vector<std::uint8_t> encode_reliable(std::uint32_t sequence,
                                               const SampRpcMessage& rpc) const;
    std::vector<std::uint8_t> encode_foot_sync(std::uint32_t sequence,
                                               const SampFootSync& sync) const;
    std::vector<std::uint8_t> encode_vehicle_sync(std::uint32_t sequence,
                                                  const SampVehicleSync& sync) const;
    std::vector<std::uint8_t> encode_passenger_sync(std::uint32_t sequence,
                                                    const SampPassengerSync& sync) const;
    static std::vector<std::uint8_t> encode_ack(std::uint32_t sequence);
    SampPacketEvent decode(const std::vector<std::uint8_t>& packet);
    std::uint32_t next_sequence() const noexcept { return next_sequence_; }
    std::uint32_t highest_received() const noexcept { return highest_received_; }

private:
    std::vector<std::uint8_t> frame(std::uint32_t sequence,
                                    const std::vector<std::uint8_t>& body) const;
    std::uint16_t mtu_;
    std::uint32_t next_sequence_ = 0;
    std::uint32_t highest_received_ = 0;
    bool received_any_ = false;
    std::optional<std::uint32_t> last_movement_sequence_;
};

class SampClientSession {
public:
    ~SampClientSession() { disconnect(); }
    bool connect(const SampEndpoint& endpoint, const char* nickname,
                 std::uint32_t challenge, std::uint32_t timeout_ms = 2000);
    SampPacketEvent poll(std::uint32_t timeout_ms = 0);
    bool send_vehicle_sync(const SampVehicleSync& sync);
    bool send_passenger_sync(const SampPassengerSync& sync);
    bool notify_vehicle(std::uint16_t id, bool entering);
    bool send_foot_sync(const SampFootSync& sync);
    SampPlayState play_state() const noexcept { std::lock_guard<std::recursive_mutex> lock(transport_mutex_);return play_state_; }
    std::optional<SampPlayerSpawn> take_spawn() { std::lock_guard<std::recursive_mutex> lock(transport_mutex_);return std::exchange(pump_enabled_?delivered_spawn_:approved_spawn_, {}); }
    // Optional transport-only pump. Receives/acknowledges the actual wire
    // protocol even while the game/render thread is preparing a heavy frame.
    void start_background_pump();
    bool send_chat(const char* message);
    bool send_dialog_response(const SampDialogResponse& response);
    bool send_textdraw_selection(std::uint16_t id, bool player_textdraw = false);
    bool send_pickup_collected(std::int32_t id);
    bool send_model_file_request(std::uint32_t checksum, bool txd);
    bool send_model_download_completed();
    std::size_t retransmit_due(std::uint32_t interval_ms = 250,
                               std::uint8_t max_attempts = 3);
    void disconnect() noexcept;
    SampConnectionState state() const noexcept { std::lock_guard<std::recursive_mutex> lock(transport_mutex_);return connection_.state(); }
    const SampPlayerSpawn* local_spawn() const noexcept {
        // Copy before returning a pointer so background transport never
        // invalidates storage observed by the caller.
        thread_local std::optional<SampPlayerSpawn> snapshot;
        std::lock_guard<std::recursive_mutex> lock(transport_mutex_);
        snapshot=spawn_;
        return snapshot.has_value()?&*snapshot:nullptr;
    }

private:
    struct QueuedEvent { SampPacketEvent event; std::optional<SampPlayerSpawn> spawn; };
    mutable std::recursive_mutex transport_mutex_;
    std::thread pump_thread_;
    std::atomic<bool> pump_stop_{false};
    bool pump_enabled_=false;
    std::deque<QueuedEvent> queued_events_;
    std::optional<SampPlayerSpawn> delivered_spawn_;
    SampPacketEvent poll_transport(std::uint32_t timeout_ms);
    void disconnect_transport() noexcept;
    struct Pending { std::uint32_t sequence; std::vector<std::uint8_t> packet; std::uint8_t attempts; std::chrono::steady_clock::time_point sent; };
    SampPacketEvent read_legacy(std::uint32_t timeout_ms);
    std::deque<legacy::Message> incoming_;
    legacy::Receiver receiver_;
    bool legacy_transport_ = true;
    bool send_rpc(const SampRpcMessage& rpc);
    void handle_spawn_rpc(const SampRpcMessage& rpc);
    void set_play_state(SampPlayState state);
    SampConnection connection_;
    SampSessionCodec codec_;
    std::uint32_t send_sequence_ = 0;
    std::optional<SampPlayerSpawn> spawn_;
    std::optional<SampPlayerSpawn> spawn_info_, approved_spawn_;
    std::uint16_t assigned_player_id_ = 0;
    SampPlayState play_state_ = SampPlayState::disconnected;
    std::chrono::steady_clock::time_point last_packet_{}, stage_since_{};
    std::vector<Pending> pending_;
};

std::vector<std::uint8_t> encode_samp_login(const char* nickname,
                                             std::uint32_t challenge,
                                             std::uint32_t client_version = 4057,
                                             const char* version_string = "0.3.7",
                                             const char* key = "");
bool decode_samp_player_spawn(const SampRpcMessage& rpc, SampPlayerSpawn& spawn);
bool decode_samp_chat(const SampRpcMessage& rpc, SampChatMessage& message);
bool decode_samp_dialog(const SampRpcMessage& rpc, SampDialog& dialog);
std::vector<std::uint8_t> encode_samp_dialog_response(const SampDialogResponse& response);
bool decode_samp_textdraw(const SampRpcMessage& rpc, SampTextDraw& textdraw);
bool decode_samp_quit(const SampRpcMessage& rpc, std::uint16_t& player_id, std::uint8_t& reason);

} // namespace aura
