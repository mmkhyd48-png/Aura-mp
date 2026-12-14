#include "aura/samp_session.hpp"

#include <cmath>
#include <algorithm>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>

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
std::uint16_t get_u16(const std::vector<std::uint8_t>& data, std::size_t offset) {
    return static_cast<std::uint16_t>(data[offset] | (data[offset + 1] << 8));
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
    std::vector<std::uint8_t> body{rpc_marker, rpc.id};
    body.insert(body.end(), rpc.payload.begin(), rpc.payload.end());
    return frame(sequence, body);
}

std::vector<std::uint8_t> SampSessionCodec::encode_foot_sync(
    std::uint32_t sequence, const SampFootSync& sync) const {
    const auto body = encode_samp_foot_sync(sync);
    if (body.empty() || body.size() + 7 > mtu_) return {};
    return frame(sequence, body);
}

std::vector<std::uint8_t> SampSessionCodec::frame(
    std::uint32_t sequence, const std::vector<std::uint8_t>& body) const {
    std::vector<std::uint8_t> packet{0x84};
    packet.push_back(static_cast<std::uint8_t>(sequence));
    packet.push_back(static_cast<std::uint8_t>(sequence >> 8));
    packet.push_back(static_cast<std::uint8_t>(sequence >> 16));
    packet.push_back(0x00); // reliability and split flags
    put_u16(packet, static_cast<std::uint16_t>(body.size() * 8));
    packet.insert(packet.end(), body.begin(), body.end());
    return packet;
}

std::vector<std::uint8_t> SampSessionCodec::encode_ack(std::uint32_t sequence) {
    return {0xc0, 1, 0, 1, static_cast<std::uint8_t>(sequence),
            static_cast<std::uint8_t>(sequence >> 8), static_cast<std::uint8_t>(sequence >> 16)};
}

SampPacketEvent SampSessionCodec::decode(const std::vector<std::uint8_t>& packet) {
    SampPacketEvent event;
    if (packet.empty() || packet.size() > mtu_) { event.kind = SampPacketKind::malformed; return event; }
    if (packet[0] == connection_accepted) {
        event.kind = packet.size() >= 26 ? SampPacketKind::connection_accepted
                                         : SampPacketKind::malformed;
        return event;
    }
    if (packet[0] == ack || packet[0] == nack) {
        event.kind = packet.size() >= 7 ? (packet[0] == ack ? SampPacketKind::ack
                                                            : SampPacketKind::nack)
                                       : SampPacketKind::malformed;
        if (event.kind != SampPacketKind::malformed && packet[1] == 1 && packet[2] == 0 && packet[3] == 1)
            event.sequence = static_cast<std::uint32_t>(packet[4]) |
                (static_cast<std::uint32_t>(packet[5]) << 8) |
                (static_cast<std::uint32_t>(packet[6]) << 16);
        else if (event.kind != SampPacketKind::malformed) event.kind = SampPacketKind::malformed;
        return event;
    }
    if (packet[0] < connected_min || packet[0] > connected_max || packet.size() < 10) {
        event.kind = SampPacketKind::ignored;
        return event;
    }
    event.sequence = get_u24(packet);
    if (packet[4] != 0x00) { event.kind = SampPacketKind::malformed; return event; }
    const auto bit_length = static_cast<std::uint16_t>(packet[5] | (packet[6] << 8));
    const auto body_size = (bit_length + 7) / 8;
    if (body_size < 2 || body_size > packet.size() - 7) {
        event.kind = SampPacketKind::malformed;
        return event;
    }
    const auto is_newer = [sequence = event.sequence](std::uint32_t previous) {
        const auto delta = (sequence - previous) & 0xffffff;
        return delta != 0 && delta < 0x800000;
    };
    if (packet[7] == samp_foot_sync_id) {
        // Movement can arrive ahead of an RPC in a lower-numbered datagram.
        if (last_movement_sequence_ && !is_newer(*last_movement_sequence_)) return event;
        event.movement = decode_samp_foot_sync(packet.data() + 7, bit_length);
        if (!event.movement) { event.kind = SampPacketKind::malformed; return event; }
        event.kind = SampPacketKind::foot_sync;
        last_movement_sequence_ = event.sequence;
    } else if (packet[7] == rpc_marker && bit_length % 8 == 0) {
        if (received_any_ && !is_newer(highest_received_)) return event;
        event.kind = SampPacketKind::rpc;
        event.rpc.id = packet[8];
        event.rpc.payload.assign(packet.begin() + 9, packet.begin() + 7 + body_size);
        highest_received_ = event.sequence;
        received_any_ = true;
    }
    return event;
}

std::vector<std::uint8_t> encode_samp_login(const char* nickname,
                                             std::uint32_t challenge,
                                             std::uint32_t client_version,
                                             const char* version_string,
                                             const char* key) {
    if (nickname == nullptr || std::strlen(nickname) < 3 || std::strlen(nickname) > 24)
        throw std::invalid_argument("Invalid SA-MP nickname");
    std::vector<std::uint8_t> payload;
    put_u32(payload, client_version);
    payload.push_back(1); // SA-MP client mod marker
    payload.push_back(static_cast<std::uint8_t>(std::strlen(nickname)));
    payload.insert(payload.end(), nickname, nickname + std::strlen(nickname));
    put_u32(payload, challenge);
    if (key == nullptr || version_string == nullptr || std::strlen(key) > 16 || std::strlen(version_string) > 16)
        throw std::invalid_argument("Invalid SA-MP client metadata");
    payload.push_back(static_cast<std::uint8_t>(std::strlen(key)));
    payload.insert(payload.end(), key, key + std::strlen(key));
    payload.push_back(static_cast<std::uint8_t>(std::strlen(version_string)));
    payload.insert(payload.end(), version_string, version_string + std::strlen(version_string));
    return payload;
}

bool decode_samp_player_spawn(const SampRpcMessage& rpc, SampPlayerSpawn& spawn) {
    if (rpc.id != 32 || (rpc.payload.size() != 50 && rpc.payload.size() != 54)) return false;
    spawn.player_id = get_u16(rpc.payload, 0);
    spawn.team = rpc.payload[2];
    spawn.skin = get_u32(rpc.payload, 3);
    std::size_t offset = 7;
    if (rpc.payload.size() == 54) { spawn.custom_skin = get_u32(rpc.payload, offset); offset += 4; }
    spawn.position = {get_float(rpc.payload, offset), get_float(rpc.payload, offset + 4), get_float(rpc.payload, offset + 8)};
    spawn.yaw = get_float(rpc.payload, offset + 12);
    return std::all_of(spawn.position.begin(), spawn.position.end(),
                       [](double value) { return std::isfinite(value); }) &&
           std::isfinite(spawn.yaw);
}

bool decode_samp_chat(const SampRpcMessage& rpc, SampChatMessage& message) {
    if (rpc.id != 93 || rpc.payload.empty()) return false;
    const auto length = rpc.payload[0];
    if (length > 128 || rpc.payload.size() != static_cast<std::size_t>(length) + 5) return false;
    message.text.assign(reinterpret_cast<const char*>(rpc.payload.data() + 1), length);
    message.colour = get_u32(rpc.payload, 1 + length);
    return true;
}

bool decode_samp_quit(const SampRpcMessage& rpc, std::uint16_t& player_id, std::uint8_t& reason) {
    if (rpc.id != 138 || rpc.payload.size() != 3) return false;
    player_id = get_u16(rpc.payload, 0);
    reason = rpc.payload[2];
    return true;
}

bool SampClientSession::connect(const SampEndpoint& endpoint, const char* nickname,
                                std::uint32_t challenge, std::uint32_t timeout_ms) {
    disconnect();
    const SampRpcMessage login{25, encode_samp_login(nickname, challenge)};
    if (!connection_.connect(endpoint, timeout_ms)) return false;
    codec_ = SampSessionCodec(connection_.negotiated_mtu());
    const auto sequence = send_sequence_++;
    auto packet = codec_.encode_reliable(sequence, login);
    if (!connection_.send(packet)) {
        connection_.disconnect();
        return false;
    }
    pending_.push_back({sequence, std::move(packet), 1, std::chrono::steady_clock::now()});
    return true;
}

void SampClientSession::disconnect() noexcept {
    connection_.disconnect();
    pending_.clear();
    spawn_.reset();
    send_sequence_ = 0;
}

bool SampClientSession::send_foot_sync(const SampFootSync& sync) {
    if (state() != SampConnectionState::connected) return false;
    const auto packet = codec_.encode_foot_sync(send_sequence_, sync);
    if (packet.empty() || !connection_.send(packet)) return false;
    ++send_sequence_;
    return true;
}

bool SampClientSession::send_chat(const char* message) {
    if (message == nullptr || std::strlen(message) > 128 || state() != SampConnectionState::connected) return false;
    const auto length = std::strlen(message);
    SampRpcMessage rpc{101, {static_cast<std::uint8_t>(length)}};
    rpc.payload.insert(rpc.payload.end(), message, message + length);
    const auto sequence = send_sequence_++;
    auto packet = codec_.encode_reliable(sequence, rpc);
    if (!connection_.send(packet)) return false;
    pending_.push_back({sequence, std::move(packet), 1, std::chrono::steady_clock::now()});
    return true;
}

std::size_t SampClientSession::retransmit_due(std::uint32_t interval_ms, std::uint8_t max_attempts) {
    if (interval_ms == 0 || max_attempts == 0) return 0;
    const auto now = std::chrono::steady_clock::now();
    std::size_t resent = 0;
    for (auto& pending : pending_) {
        if (pending.attempts >= max_attempts ||
            now - pending.sent < std::chrono::milliseconds(interval_ms)) continue;
        if (connection_.send(pending.packet)) {
            ++pending.attempts;
            pending.sent = now;
            ++resent;
        }
    }
    return resent;
}

SampPacketEvent SampClientSession::poll(std::uint32_t timeout_ms) {
    std::vector<std::uint8_t> packet;
    if (!connection_.receive(packet, timeout_ms)) return {};
    auto event = codec_.decode(packet);
    if (event.kind == SampPacketKind::ack || event.kind == SampPacketKind::nack) {
        pending_.erase(std::remove_if(pending_.begin(), pending_.end(),
            [sequence = event.sequence](const Pending& item){ return item.sequence == sequence; }), pending_.end());
    }
    if (event.kind == SampPacketKind::rpc) {
        SampPlayerSpawn next;
        if (decode_samp_player_spawn(event.rpc, next)) spawn_ = next;
        const auto ack = SampSessionCodec::encode_ack(event.sequence);
        connection_.send(ack);
    }
    return event;
}
} // namespace aura
