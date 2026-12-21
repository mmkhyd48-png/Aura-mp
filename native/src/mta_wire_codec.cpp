#include "aura/mta_wire_codec.hpp"

#include <array>
#include <cmath>
#include <cstring>

namespace aura {
namespace {
constexpr std::array<std::uint8_t, 4> kMagic = {'A', 'U', 'R', 'A'};

void append_u16(MtaTransport::Bytes& out, std::uint16_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
}

void append_u32(MtaTransport::Bytes& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 24) & 0xFF));
}

void append_f32(MtaTransport::Bytes& out, double v) {
    const float f = std::isfinite(v) ? static_cast<float>(v) : 0.0f;
    std::uint32_t bits = 0;
    std::memcpy(&bits, &f, sizeof(bits));
    append_u32(out, bits);
}

std::uint16_t read_u16(const std::uint8_t* p) {
    return static_cast<std::uint16_t>(p[0] | (static_cast<std::uint16_t>(p[1]) << 8));
}

std::uint32_t read_u32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) |
           (static_cast<std::uint32_t>(p[3]) << 24);
}
} // namespace

std::uint32_t AuraMtaWireCodec::crc32(const std::uint8_t* data, std::size_t size) noexcept {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < size; ++i) {
        crc ^= static_cast<std::uint32_t>(data[i]);
        for (int bit = 0; bit < 8; ++bit) {
            const std::uint32_t mask = -(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

bool AuraMtaWireCodec::encode_frame(MtaWireFrameKind kind, std::uint32_t seq,
                                    std::uint32_t ack, const MtaTransport::Bytes& payload,
                                    MtaTransport::Bytes& out, std::string& error) {
    if (payload.size() > kMaxPayload) {
        error = "MTA frame payload exceeds 1,400-byte limit";
        return false;
    }
    out.clear();
    out.reserve(kHeaderSize + payload.size() + kTrailerSize);
    out.insert(out.end(), kMagic.begin(), kMagic.end());
    out.push_back(kVersion);
    out.push_back(static_cast<std::uint8_t>(kind));
    append_u32(out, seq);
    append_u32(out, ack);
    append_u16(out, static_cast<std::uint16_t>(payload.size()));
    out.insert(out.end(), payload.begin(), payload.end());
    const std::uint32_t checksum = crc32(out.data(), out.size());
    append_u32(out, checksum);
    return true;
}

bool AuraMtaWireCodec::decode_frame(const MtaTransport::Bytes& datagram,
                                    MtaWireFrameKind& kind, std::uint32_t& seq,
                                    std::uint32_t& ack, MtaTransport::Bytes& payload,
                                    std::string& error) {
    if (datagram.size() < kHeaderSize + kTrailerSize) {
        error = "MTA datagram too short";
        return false;
    }
    for (std::size_t i = 0; i < kMagic.size(); ++i) {
        if (datagram[i] != kMagic[i]) {
            error = "Invalid MTA frame magic";
            return false;
        }
    }
    if (datagram[4] != kVersion) {
        error = "Unsupported MTA frame version";
        return false;
    }
    const std::uint16_t len = read_u16(datagram.data() + 14);
    if (len > kMaxPayload || datagram.size() != kHeaderSize + len + kTrailerSize) {
        error = "MTA frame length mismatch";
        return false;
    }
    const std::uint32_t expected_crc = read_u32(datagram.data() + kHeaderSize + len);
    const std::uint32_t actual_crc = crc32(datagram.data(), kHeaderSize + len);
    if (expected_crc != actual_crc) {
        error = "MTA frame checksum mismatch";
        return false;
    }
    kind = static_cast<MtaWireFrameKind>(datagram[5]);
    seq = read_u32(datagram.data() + 6);
    ack = read_u32(datagram.data() + 10);
    payload.assign(datagram.begin() + kHeaderSize, datagram.begin() + kHeaderSize + len);
    return true;
}

bool AuraMtaWireCodec::begin(const std::string& host, std::uint16_t port,
                             const std::string& nickname, MtaTransport::Bytes& datagram,
                             std::string& error) {
    if (host.empty() || port == 0 || nickname.empty() || nickname.size() > 24) {
        error = "Invalid MTA hello parameters";
        return false;
    }
    next_seq_ = 1;
    last_ack_ = 0;
    MtaTransport::Bytes payload;
    payload.push_back(static_cast<std::uint8_t>(nickname.size()));
    payload.insert(payload.end(), nickname.begin(), nickname.end());
    append_u16(payload, port);
    return encode_frame(MtaWireFrameKind::hello, next_seq_++, last_ack_, payload, datagram, error);
}

bool AuraMtaWireCodec::encode_client(const MtaTransport::Bytes& packet,
                                     MtaTransport::Bytes& datagram,
                                     std::string& error) {
    return encode_frame(MtaWireFrameKind::payload, next_seq_++, last_ack_, packet, datagram, error);
}

bool AuraMtaWireCodec::encode_movement(const MtaMovement& movement,
                                       MtaTransport::Bytes& datagram,
                                       std::string& error) {
    MtaTransport::Bytes payload;
    payload.reserve(46);
    payload.push_back(static_cast<std::uint8_t>(movement.mode));
    append_u32(payload, movement.vehicle);
    payload.push_back(movement.seat);
    for (double c : movement.position) append_f32(payload, c);
    for (double c : movement.velocity) append_f32(payload, c);
    append_f32(payload, movement.yaw);
    append_f32(payload, movement.strafe);
    append_f32(payload, movement.forward);
    const std::uint8_t flags = (movement.jump ? 1u : 0u) |
                               (movement.sprint ? 2u : 0u) |
                               (movement.crouch ? 4u : 0u);
    payload.push_back(flags);
    return encode_frame(MtaWireFrameKind::movement, next_seq_++, last_ack_, payload, datagram, error);
}

bool AuraMtaWireCodec::decode(const MtaTransport::Bytes& datagram,
                              std::vector<MtaWireEvent>& events,
                              std::string& error) {
    MtaWireFrameKind kind{};
    std::uint32_t seq = 0;
    std::uint32_t ack = 0;
    MtaTransport::Bytes payload;
    if (!decode_frame(datagram, kind, seq, ack, payload, error)) {
        return false;
    }
    switch (kind) {
    case MtaWireFrameKind::challenge:
        events.push_back({MtaWireEvent::Kind::challenge, MtaSecurityEvent::login_denied, std::move(payload)});
        break;
    case MtaWireFrameKind::security: {
        if (payload.size() != 1 || payload[0] > 3) {
            error = "Invalid MTA security event payload";
            return false;
        }
        events.push_back({MtaWireEvent::Kind::security, static_cast<MtaSecurityEvent>(payload[0]), {}});
        break;
    }
    case MtaWireFrameKind::payload:
        events.push_back({MtaWireEvent::Kind::payload, MtaSecurityEvent::login_denied, std::move(payload)});
        break;
    case MtaWireFrameKind::closed:
        events.push_back({MtaWireEvent::Kind::closed, MtaSecurityEvent::login_denied, {}});
        break;
    default:
        error = "Unexpected MTA frame kind";
        return false;
    }
    if (seq > last_ack_) last_ack_ = seq;
    return true;
}

} // namespace aura
