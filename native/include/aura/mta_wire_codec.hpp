#pragma once

#include "aura/mta_socket_transport.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace aura {

// Clean-room, independently licensed framing codec for Aura's open MTA-style
// UDP transport (`AURA` magic + version 2 + sequence/ack + CRC32).
//
// This does NOT implement or bypass closed-source MTA Blue `netc` or its
// anti-cheat checks. It provides a verified, bounded wire format for
// a controlled loopback fixture and end-to-end MtaSocketTransport testing.
// No retransmission, server authentication, encrypted transport or remote
// endpoint support: never route real MTA server joins through this codec.
//
// Frame layout (little-endian):
//   [0..3]   magic "AURA" (0x41 0x55 0x52 0x41)
//   [4]      version (2)
//   [5]      frame kind (MtaWireFrameKind)
//   [6..9]   sequence (uint32)
//   [10..13] ack (uint32)
//   [14..15] payload length (uint16, <= kMaxPayload)
//   [16..N]  payload bytes
//   [N+1..N+4] CRC32 over bytes [0..N]
enum class MtaWireFrameKind : std::uint8_t {
    hello = 1,
    challenge = 2,
    security = 3,
    payload = 4,
    movement = 5,
    closed = 6,
};

class AuraMtaWireCodec final : public MtaWireCodec {
public:
    static constexpr std::uint8_t kVersion = 2;
    static constexpr std::size_t kHeaderSize = 16;
    static constexpr std::size_t kTrailerSize = 4;
    static constexpr std::size_t kMaxPayload = 1400; // fits typical IPv4/IPv6 Ethernet MTU

    bool begin(const std::string& host, std::uint16_t port,
               const std::string& nickname, MtaTransport::Bytes& datagram,
               std::string& error) override;
    bool encode_client(const MtaTransport::Bytes& packet,
                       MtaTransport::Bytes& datagram,
                       std::string& error) override;
    bool encode_movement(const MtaMovement& movement,
                         MtaTransport::Bytes& datagram,
                         std::string& error) override;
    bool decode(const MtaTransport::Bytes& datagram,
                std::vector<MtaWireEvent>& events,
                std::string& error) override;

    // Helpers for compatible server/test peers and diagnostics.
    static bool encode_frame(MtaWireFrameKind kind, std::uint32_t seq,
                             std::uint32_t ack, const MtaTransport::Bytes& payload,
                             MtaTransport::Bytes& out, std::string& error);
    static bool decode_frame(const MtaTransport::Bytes& datagram,
                             MtaWireFrameKind& kind, std::uint32_t& seq,
                             std::uint32_t& ack, MtaTransport::Bytes& payload,
                             std::string& error);
    static std::uint32_t crc32(const std::uint8_t* data, std::size_t size) noexcept;

    std::uint32_t next_sequence() const noexcept { return next_seq_; }
    std::uint32_t last_ack() const noexcept { return last_ack_; }

private:
    std::uint32_t next_seq_ = 1;
    std::uint32_t last_ack_ = 0;
};

} // namespace aura
