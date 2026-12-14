#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace aura {

inline constexpr std::uint8_t samp_foot_sync_id = 207;

struct SampFootSync {
    std::uint16_t player_id = 0; // Present only in the server broadcast.
    std::uint16_t left_right = 0;
    std::uint16_t up_down = 0;
    std::uint16_t keys = 0;
    std::array<float, 3> position{};
    std::array<float, 4> rotation{0, 0, 0, 1}; // x, y, z, w
    std::uint8_t health = 100;
    std::uint8_t armour = 0;
    std::uint8_t weapon_and_key = 0;
    std::uint8_t special_action = 0;
    std::array<float, 3> velocity{};
    std::array<float, 3> surfing_offset{};
    std::uint16_t surfing_id = 0; // Wire ID, including the offset for objects.
    std::uint16_t animation_id = 0;
    std::uint16_t animation_flags = 0;
};

inline constexpr std::uint8_t samp_vehicle_sync_id = 200;
inline constexpr std::uint8_t samp_passenger_sync_id = 211;

struct SampVehicleSync {
    SampFootSync driver;
    std::uint16_t vehicle_id = 0;
    float vehicle_health = 1000;
    bool siren = false, landing_gear = false, has_trailer = false;
    std::uint16_t trailer_id = 0;
    std::uint32_t hydra_thrust = 0;
};

// open.mp/SA-MP PlayerPassengerSync (packet 211). The wire order is the
// authoritative vehicle.hpp order: vehicle, drive-by/seat/weapon, vitals,
// keys and an uncompressed position vector.
struct SampPassengerSync {
    std::uint16_t player_id = 0;
    std::uint16_t vehicle_id = 0;
    std::uint16_t drive_by_seat_weapon = 0;
    std::uint8_t health = 100;
    std::uint8_t armour = 0;
    std::uint16_t left_right = 0, up_down = 0, keys = 0;
    std::array<float, 3> position{};
};

std::vector<std::uint8_t> encode_samp_vehicle_sync(const SampVehicleSync& sync);
std::optional<SampVehicleSync> decode_samp_vehicle_sync(const std::uint8_t* body,
                                                       std::size_t bit_count);
std::optional<SampPassengerSync> decode_samp_passenger_sync(const std::uint8_t* body,
                                                            std::size_t bit_count);
std::vector<std::uint8_t> encode_samp_passenger_sync(const SampPassengerSync& sync);

// Both functions include the packet ID in the body.
std::vector<std::uint8_t> encode_samp_foot_sync(const SampFootSync& sync);
std::optional<SampFootSync> decode_samp_foot_sync(const std::uint8_t* body,
                                                 std::size_t bit_count);

} // namespace aura
