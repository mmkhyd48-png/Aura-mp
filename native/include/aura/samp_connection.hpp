#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace aura {

enum class SampConnectionState {
    disconnected,
    requesting_mtu,
    requesting_connection,
    connected,
    requesting_cookie,
    authenticating,
};

enum class SampTransport { legacy, loopback_fixture };

struct SampEndpoint {
    std::string host;
    std::uint16_t port = 7777;
    SampTransport transport = SampTransport::legacy;
};

// Owns the game socket and establishes the legacy RakNet transport.
// Game login and RPCs run through SampClientSession after transport acceptance.
class SampConnection {
public:
    SampConnection() = default;
    ~SampConnection();
    SampConnection(const SampConnection&) = delete;
    SampConnection& operator=(const SampConnection&) = delete;

    bool connect(const SampEndpoint& endpoint, std::uint32_t timeout_ms = 2000);
    bool send(const std::vector<std::uint8_t>& packet) const;
    bool receive(std::vector<std::uint8_t>& packet, std::uint32_t timeout_ms) const;
    void disconnect() noexcept;
    SampConnectionState state() const noexcept { return state_; }
    std::uint32_t token() const noexcept { return token_; }
    std::uint16_t first_sequence() const noexcept { return first_sequence_; }
    std::uint16_t negotiated_mtu() const noexcept { return mtu_; }

private:
    bool connect_legacy(const SampEndpoint& endpoint, std::uint32_t timeout_ms);
    int socket_ = -1;
    std::uint16_t legacy_port_ = 0;
    std::uint16_t first_sequence_ = 0;
    std::uint32_t token_ = 0;
    SampConnectionState state_ = SampConnectionState::disconnected;
    std::uint16_t mtu_ = 0;
};

} // namespace aura
