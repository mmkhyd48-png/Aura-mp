#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace aura {
// Decode the legacy SA-MP/RakNet default English StringCompressor field at a
// byte offset. Optional exact bit length comes from the RPC envelope. With no
// bit count available, only zero storage padding (at most seven bits) is
// accepted after the encoded field. The output is bounded raw text bytes.
std::optional<std::string> decode_samp_compressed_string(
    const std::vector<std::uint8_t>& data, std::size_t byte_offset,
    std::optional<std::size_t> payload_bits, std::size_t max_bytes);
}
