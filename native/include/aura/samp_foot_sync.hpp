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

// Both functions include the packet ID in the body.
std::vector<std::uint8_t> encode_samp_foot_sync(const SampFootSync& sync);
std::optional<SampFootSync> decode_samp_foot_sync(const std::uint8_t* body,
                                                 std::size_t bit_count);

} // namespace aura
