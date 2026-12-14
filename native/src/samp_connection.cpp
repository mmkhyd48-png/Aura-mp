#include "aura/samp_connection.hpp"
#include "aura/samp_legacy.hpp"

#include <algorithm>

#include <array>
#include <chrono>
#include <cstring>
#include <random>
#include <limits>
#include <stdexcept>
#include <vector>

#if defined(_WIN32)
#error "SampConnection currently requires POSIX sockets"
#endif
#include <arpa/inet.h>
#include <netdb.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

namespace aura {
namespace {
constexpr std::array<std::uint8_t, 16> magic = {
    0x00, 0xff, 0xff, 0x00, 0xfe, 0xfe, 0xfe, 0xfe,
    0xfd, 0xfd, 0xfd, 0xfd, 0x12, 0x34, 0x56, 0x78};
constexpr std::uint8_t open_request_1 = 0x05;
constexpr std::uint8_t open_reply_1 = 0x06;
constexpr std::uint8_t open_request_2 = 0x07;
constexpr std::uint8_t open_reply_2 = 0x08;
constexpr std::uint8_t protocol = 10;
constexpr std::uint16_t max_mtu = 1492;

void append_u16(std::vector<std::uint8_t>& packet, std::uint16_t value) {
    packet.push_back(static_cast<std::uint8_t>(value >> 8));
    packet.push_back(static_cast<std::uint8_t>(value));
}

void append_u64(std::vector<std::uint8_t>& packet, std::uint64_t value) {
    for (int shift = 56; shift >= 0; shift -= 8)
        packet.push_back(static_cast<std::uint8_t>(value >> shift));
}

bool receive_packet(int socket, std::vector<std::uint8_t>& packet,
                    std::uint32_t timeout_ms) {
    pollfd descriptor{socket, POLLIN, 0};
    const auto bounded = std::min<std::uint32_t>(timeout_ms, std::numeric_limits<int>::max());
    const int ready = poll(&descriptor, 1, static_cast<int>(bounded));
    if (ready <= 0 || !(descriptor.revents & POLLIN)) return false;
    std::array<std::uint8_t, 2048> buffer{};
    const auto count = recv(socket, buffer.data(), buffer.size(), 0);
    if (count <= 0) return false;
    packet.assign(buffer.begin(), buffer.begin() + count);
    return true;
}

bool has_magic(const std::vector<std::uint8_t>& packet, std::size_t offset) {
    return packet.size() >= offset + magic.size() &&
           std::memcmp(packet.data() + offset, magic.data(), magic.size()) == 0;
}

std::uint64_t random_guid() {
    std::random_device device;
    std::mt19937_64 generator(device());
    return generator();
}
} // namespace

SampConnection::~SampConnection() { disconnect(); }

void SampConnection::disconnect() noexcept {
    if (socket_ >= 0) close(socket_);
    socket_ = -1;
    mtu_ = 0;
    legacy_port_ = 0;
    first_sequence_ = 0;
    token_ = 0;
    state_ = SampConnectionState::disconnected;
}

bool SampConnection::connect(const SampEndpoint& endpoint, std::uint32_t timeout_ms) {
    disconnect();
    if (endpoint.host.empty() || endpoint.port == 0 || timeout_ms == 0) return false;

    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    addrinfo* result = nullptr;
    const auto service = std::to_string(endpoint.port);
    if (getaddrinfo(endpoint.host.c_str(), service.c_str(), &hints, &result) != 0 ||
        result == nullptr) return false;
    socket_ = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
    if (socket_ < 0 || ::connect(socket_, result->ai_addr, result->ai_addrlen) != 0) {
        freeaddrinfo(result);
        disconnect();
        return false;
    }
    freeaddrinfo(result);

    if (endpoint.transport == SampTransport::legacy) {
        if (connect_legacy(endpoint, timeout_ms)) return true;
        disconnect();
        return false;
    }
    const auto started = std::chrono::steady_clock::now();
    const auto remaining = [&]() -> std::uint32_t {
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - started).count();
        return elapsed >= timeout_ms ? 0 : timeout_ms - static_cast<std::uint32_t>(elapsed);
    };

    state_ = SampConnectionState::requesting_mtu;
    std::vector<std::uint8_t> request1{open_request_1};
    request1.insert(request1.end(), magic.begin(), magic.end());
    request1.push_back(protocol);
    request1.insert(request1.end(), max_mtu - request1.size(), 0);
    if (::send(socket_, request1.data(), request1.size(), 0) !=
        static_cast<ssize_t>(request1.size())) {
        disconnect();
        return false;
    }
    std::vector<std::uint8_t> reply;
    if (!receive_packet(socket_, reply, remaining()) || reply.size() < 28 ||
        reply[0] != open_reply_1 || !has_magic(reply, 1)) {
        disconnect();
        return false;
    }
    const std::uint16_t mtu = static_cast<std::uint16_t>((reply[26] << 8) | reply[27]);
    if (mtu < 576 || mtu > max_mtu) {
        disconnect();
        return false;
    }
    mtu_ = mtu;

    state_ = SampConnectionState::requesting_connection;
    std::vector<std::uint8_t> request2{open_request_2};
    request2.insert(request2.end(), magic.begin(), magic.end());
    request2.insert(request2.end(), reply.begin() + 17, reply.begin() + 25);
    append_u64(request2, random_guid());
    append_u16(request2, mtu_);
    append_u64(request2, static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count()));
    if (::send(socket_, request2.data(), request2.size(), 0) !=
        static_cast<ssize_t>(request2.size())) {
        disconnect();
        return false;
    }
    if (!receive_packet(socket_, reply, remaining()) || reply.size() < 35 ||
        reply[0] != open_reply_2 || !has_magic(reply, 1)) {
        disconnect();
        return false;
    }
    state_ = SampConnectionState::connected;
    return true;
}

bool SampConnection::connect_legacy(const SampEndpoint& endpoint, std::uint32_t timeout_ms) {
    using Clock = std::chrono::steady_clock;
    const auto deadline = Clock::now() + std::chrono::milliseconds(timeout_ms);
    const auto retry_interval = std::chrono::milliseconds(250);
    legacy_port_ = endpoint.port;
    mtu_ = 576; // Conservative local budget. The legacy exchange sends no MTU.
    state_ = SampConnectionState::requesting_cookie;

    std::vector<std::uint8_t> outbound{24, 0, 0};
    std::vector<std::uint8_t> received;
    auto retry = Clock::now();
    while (Clock::now() < deadline) {
        const auto now = Clock::now();
        if (now >= retry) {
            if (!send(outbound)) return false;
            retry = now + retry_interval;
        }
        const auto wait = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::min(deadline, retry) - now).count();
        if (!receive(received, static_cast<std::uint32_t>(std::max<std::int64_t>(0, wait)))) continue;
        if (state_ == SampConnectionState::requesting_cookie ||
            state_ == SampConnectionState::requesting_connection) {
            if (received.size() == 3 && received[0] == 26) {
                outbound = {24, static_cast<std::uint8_t>(received[1] ^ 0x69),
                                static_cast<std::uint8_t>(received[2] ^ 0x69)};
                state_ = SampConnectionState::requesting_connection;
            } else if (received.size() == 2 && received[0] == 25 && received[1] == 0) {
                outbound = legacy::encode(first_sequence_++, 8, {11});
                state_ = SampConnectionState::authenticating;
            } else if (received.size() <= 2 && (received[0] == 31 || received[0] == 36)) {
                return false;
            } else {
                continue;
            }
            retry = Clock::now();
            continue;
        }

        const auto datagram = legacy::decode(received);
        if (!datagram) continue;
        if (first_sequence_ == 3 &&
            std::any_of(datagram->acknowledgements.begin(), datagram->acknowledgements.end(),
                        [](const auto& range) { return range.first <= 2 && range.second >= 2; })) {
            state_ = SampConnectionState::connected;
            return true;
        }
        for (const auto& message : datagram->messages) {
            if (message.reliability >= 8 && !send(legacy::ack(message.sequence))) return false;
            if (message.body.empty()) continue;
            if (message.body[0] == 12 && first_sequence_ == 1) {
                const auto response = legacy::respond_to_auth(message.body);
                if (response.empty()) return false;
                outbound = legacy::encode(first_sequence_++, 8, response);
                retry = Clock::now();
            }
            if (message.body[0] != 34 || message.body.size() != 13 || first_sequence_ != 2) continue;

            const auto& body = message.body;
            for (unsigned i = 0; i < 4; ++i) token_ |= std::uint32_t(body[9 + i]) << (8 * i);
            sockaddr_in remote{};
            socklen_t length = sizeof(remote);
            if (getpeername(socket_, reinterpret_cast<sockaddr*>(&remote), &length) != 0) return false;
            const auto* ip = reinterpret_cast<const std::uint8_t*>(&remote.sin_addr.s_addr);
            const std::vector<std::uint8_t> confirm{30, ip[0], ip[1], ip[2], ip[3],
                static_cast<std::uint8_t>(endpoint.port), static_cast<std::uint8_t>(endpoint.port >> 8)};
            outbound = legacy::encode(first_sequence_++, 8, confirm);
            retry = Clock::now();
        }
    }
    return false;
}

bool SampConnection::send(const std::vector<std::uint8_t>& packet) const {
    if (socket_ < 0 || packet.empty()) return false;
    const auto wire = legacy_port_ ? legacy::wrap(packet, legacy_port_) : packet;
    return !wire.empty() && ::send(socket_, wire.data(), wire.size(), 0) ==
           static_cast<ssize_t>(wire.size());
}

bool SampConnection::receive(std::vector<std::uint8_t>& packet, std::uint32_t timeout_ms) const {
    return socket_ >= 0 && receive_packet(socket_, packet, timeout_ms);
}
} // namespace aura
