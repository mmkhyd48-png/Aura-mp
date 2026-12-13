#pragma once

#include "aura/samp_connection.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace aura {

struct SampRpcMessage {
    std::uint8_t id = 0;
    std::vector<std::uint8_t> payload;
};

struct SampPlayerSpawn {
    std::uint16_t player_id = 0;
    std::array<double, 3> position{};
    float yaw = 0;
    std::uint8_t team = 0;
    std::uint32_t skin = 0;
    std::uint32_t custom_skin = 0;
};
struct SampChatMessage { std::string text; std::uint32_t colour = 0; };

enum class SampPacketKind { ignored, connection_accepted, ack, nack, rpc, malformed };

struct SampPacketEvent {
    SampPacketKind kind = SampPacketKind::ignored;
    std::uint32_t sequence = 0;
    SampRpcMessage rpc;
};

// Bounded connected RakNet framing used after SampConnection completes. This
// layer deliberately leaves game-specific RPC bodies to the caller.
class SampSessionCodec {
public:
    explicit SampSessionCodec(std::uint16_t mtu = 1492);
    std::vector<std::uint8_t> encode_reliable(std::uint32_t sequence,
                                               const SampRpcMessage& rpc) const;
    static std::vector<std::uint8_t> encode_ack(std::uint32_t sequence);
    SampPacketEvent decode(const std::vector<std::uint8_t>& packet);
    std::uint32_t next_sequence() const noexcept { return next_sequence_; }
    std::uint32_t highest_received() const noexcept { return highest_received_; }

private:
    std::uint16_t mtu_;
    std::uint32_t next_sequence_ = 0;
    std::uint32_t highest_received_ = 0;
    bool received_any_ = false;
};

class SampClientSession {
public:
    bool connect(const SampEndpoint& endpoint, const char* nickname,
                 std::uint32_t challenge, std::uint32_t timeout_ms = 2000);
    SampPacketEvent poll(std::uint32_t timeout_ms = 0);
    void disconnect() noexcept { connection_.disconnect(); }
    SampConnectionState state() const noexcept { return connection_.state(); }
    const SampPlayerSpawn* local_spawn() const noexcept {
        return spawn_.has_value() ? &*spawn_ : nullptr;
    }

private:
    SampConnection connection_;
    SampSessionCodec codec_;
    std::uint32_t send_sequence_ = 0;
    std::optional<SampPlayerSpawn> spawn_;
};

std::vector<std::uint8_t> encode_samp_login(const char* nickname,
                                             std::uint32_t challenge,
                                             std::uint32_t client_version = 4057,
                                             const char* version_string = "0.3.7",
                                             const char* key = "");
bool decode_samp_player_spawn(const SampRpcMessage& rpc, SampPlayerSpawn& spawn);
bool decode_samp_chat(const SampRpcMessage& rpc, SampChatMessage& message);
bool decode_samp_quit(const SampRpcMessage& rpc, std::uint16_t& player_id, std::uint8_t& reason);

} // namespace aura
