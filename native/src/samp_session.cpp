#include "aura/samp_session.hpp"

#include <cmath>
#include <algorithm>
#include <cstring>
#include <limits>
#include <stdexcept>

namespace aura {
namespace {
constexpr std::uint8_t connected_min = 0x80;
constexpr std::uint8_t connected_max = 0x8f;
constexpr std::uint8_t connection_accepted = 0x10;
constexpr std::uint8_t ack = 0xc0;
constexpr std::uint8_t nack = 0xa0;
constexpr std::uint8_t rpc_marker = 0x01;

void put_u16(std::vector<std::uint8_t>& out, std::uint16_t value) {
    out.push_back(static_cast<std::uint8_t>(value));
    out.push_back(static_cast<std::uint8_t>(value >> 8));
}
void put_u32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    for (unsigned i = 0; i != 4; ++i) out.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
}
std::uint32_t get_u24(const std::vector<std::uint8_t>& packet) {
    return static_cast<std::uint32_t>(packet[1]) |
           (static_cast<std::uint32_t>(packet[2]) << 8) |
           (static_cast<std::uint32_t>(packet[3]) << 16);
}
std::uint32_t get_u32(const std::vector<std::uint8_t>& data, std::size_t offset) {
    return static_cast<std::uint32_t>(data[offset]) |
           (static_cast<std::uint32_t>(data[offset + 1]) << 8) |
           (static_cast<std::uint32_t>(data[offset + 2]) << 16) |
           (static_cast<std::uint32_t>(data[offset + 3]) << 24);
}
float get_float(const std::vector<std::uint8_t>& data, std::size_t offset) {
    std::uint32_t bits = get_u32(data, offset);
    float value = 0;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}
}

SampSessionCodec::SampSessionCodec(std::uint16_t mtu) : mtu_(mtu) {
    if (mtu < 576 || mtu > 1492) throw std::invalid_argument("Invalid RakNet MTU");
}

std::vector<std::uint8_t> SampSessionCodec::encode_reliable(
    std::uint32_t sequence, const SampRpcMessage& rpc) const {
    if (rpc.payload.size() > mtu_ - 12 || rpc.id == 0xff)
        throw std::invalid_argument("RPC exceeds negotiated MTU");
    std::vector<std::uint8_t> packet{0x84};
    packet.push_back(static_cast<std::uint8_t>(sequence));
    packet.push_back(static_cast<std::uint8_t>(sequence >> 8));
    packet.push_back(static_cast<std::uint8_t>(sequence >> 16));
    packet.push_back(0x00); // reliability and split flags
    put_u16(packet, static_cast<std::uint16_t>((rpc.payload.size() + 2) * 8));
    packet.push_back(rpc_marker);
    packet.push_back(rpc.id);
    packet.insert(packet.end(), rpc.payload.begin(), rpc.payload.end());
    return packet;
}

SampPacketEvent SampSessionCodec::decode(const std::vector<std::uint8_t>& packet) {
    SampPacketEvent event;
    if (packet.empty()) { event.kind = SampPacketKind::malformed; return event; }
    if (packet[0] == connection_accepted) {
        event.kind = packet.size() >= 26 ? SampPacketKind::connection_accepted
                                         : SampPacketKind::malformed;
        return event;
    }
    if (packet[0] == ack || packet[0] == nack) {
        event.kind = packet.size() >= 4 ? (packet[0] == ack ? SampPacketKind::ack
                                                            : SampPacketKind::nack)
                                       : SampPacketKind::malformed;
        if (event.kind != SampPacketKind::malformed) event.sequence = get_u24(packet);
        return event;
    }
    if (packet[0] < connected_min || packet[0] > connected_max || packet.size() < 10) {
        event.kind = SampPacketKind::ignored;
        return event;
    }
    event.sequence = get_u24(packet);
    if (received_any_ && event.sequence <= highest_received_) {
        event.kind = SampPacketKind::ignored;
        return event;
    }
    if (packet[4] != 0x00) { event.kind = SampPacketKind::malformed; return event; }
    const auto bit_length = static_cast<std::uint16_t>(packet[5] | (packet[6] << 8));
    const auto body_size = (bit_length + 7) / 8;
    if (body_size < 2 || body_size > packet.size() - 7) {
        event.kind = SampPacketKind::malformed;
        return event;
    }
    if (packet[7] != rpc_marker) { event.kind = SampPacketKind::ignored; return event; }
    highest_received_ = event.sequence;
    received_any_ = true;
    event.kind = SampPacketKind::rpc;
    event.rpc.id = packet[8];
    event.rpc.payload.assign(packet.begin() + 9, packet.begin() + 7 + body_size);
    return event;
}

std::vector<std::uint8_t> encode_samp_login(const char* nickname,
                                             std::uint32_t challenge,
                                             std::uint32_t client_version) {
    if (nickname == nullptr || std::strlen(nickname) < 3 || std::strlen(nickname) > 24)
        throw std::invalid_argument("Invalid SA-MP nickname");
    std::vector<std::uint8_t> payload;
    put_u32(payload, client_version);
    payload.push_back(1); // SA-MP client mod marker
    payload.push_back(static_cast<std::uint8_t>(std::strlen(nickname)));
    payload.insert(payload.end(), nickname, nickname + std::strlen(nickname));
    put_u32(payload, challenge);
    return payload;
}

bool decode_samp_player_spawn(const SampRpcMessage& rpc, SampPlayerSpawn& spawn) {
    // Controlled backend RPC layout. Production RPC IDs and body layouts are
    // selected by the negotiated SA-MP/open.mp backend revision.
    if (rpc.id != 32 || rpc.payload.size() != 2 + 12 + 4) return false;
    spawn.player_id = static_cast<std::uint16_t>(rpc.payload[0] | (rpc.payload[1] << 8));
    spawn.position = {get_float(rpc.payload, 2), get_float(rpc.payload, 6), get_float(rpc.payload, 10)};
    spawn.yaw = get_float(rpc.payload, 14);
    return std::all_of(spawn.position.begin(), spawn.position.end(),
                       [](double value) { return std::isfinite(value); }) &&
           std::isfinite(spawn.yaw);
}

bool SampClientSession::connect(const SampEndpoint& endpoint, const char* nickname,
                                std::uint32_t challenge, std::uint32_t timeout_ms) {
    if (!connection_.connect(endpoint, timeout_ms)) return false;
    const SampRpcMessage login{25, encode_samp_login(nickname, challenge)};
    if (!connection_.send(codec_.encode_reliable(send_sequence_++, login))) {
        connection_.disconnect();
        return false;
    }
    return true;
}

SampPacketEvent SampClientSession::poll(std::uint32_t timeout_ms) {
    std::vector<std::uint8_t> packet;
    if (!connection_.receive(packet, timeout_ms)) return {};
    auto event = codec_.decode(packet);
    if (event.kind == SampPacketKind::rpc) {
        SampPlayerSpawn next;
        if (decode_samp_player_spawn(event.rpc, next)) spawn_ = next;
    }
    return event;
}
} // namespace aura
