#pragma once
#include <cstdint>

namespace aura::samp_custom {
// Verified against open.mp Shared/NetCode/custommodels.hpp (MPL-2.0).
inline constexpr std::uint8_t model_request_rpc = 179;
inline constexpr std::uint8_t request_dff_rpc = 181;
inline constexpr std::uint8_t request_txd_rpc = 182;
inline constexpr std::uint8_t model_url_rpc = 183;
inline constexpr std::uint8_t finish_download_rpc = 184;
inline constexpr std::uint8_t download_completed_rpc = 185;
struct ModelFile { std::uint32_t checksum = 0, size = 0; };
struct ModelRequest { std::uint32_t pool_id = 0; std::int32_t virtual_world = 0, base_id = 0, new_id = 0; ModelFile dff, txd; std::uint8_t type = 0, time_on = 0, time_off = 0; };
}
