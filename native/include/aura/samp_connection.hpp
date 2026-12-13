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
};

struct SampEndpoint {
    std::string host;
    std::uint16_t port = 7777;
};

// Performs the portable RakNet offline handshake used by SA-MP/open.mp.
// This owns only the handshake socket. RPCs and synchronization are separate
// protocol layers and are intentionally not implied by a connected state.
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
    std::uint16_t negotiated_mtu() const noexcept { return mtu_; }

private:
    int socket_ = -1;
    SampConnectionState state_ = SampConnectionState::disconnected;
    std::uint16_t mtu_ = 0;
};

} // namespace aura
