#include "aura/mta_socket_transport.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

namespace aura {
namespace {
constexpr std::size_t kMaxDatagram = 65507;
constexpr std::size_t kMaxEventsPerPump = 128;
constexpr std::size_t kMaxQueuedBytes = 8u * 1024u * 1024u;

std::string bounded_error(const std::string& value) {
    if (value.size() <= 256) return value;
    return value.substr(0, 256);
}
} // namespace

MtaSocketTransport::MtaSocketTransport(std::shared_ptr<MtaWireCodec> codec)
    : codec_(std::move(codec)) {}

MtaSocketTransport::~MtaSocketTransport() {
    // Do not invoke a host callback from destruction: the owner may already
    // have destroyed the GameplaySession that supplied it. Explicit close()
    // still reports the disconnect exactly once.
    receive_ = {};
    security_ = {};
    closed_ = {};
    gameplay_ = {};
    if (fd_ >= 0) { ::close(fd_); fd_ = -1; }
}

bool MtaSocketTransport::connect(const std::string& host, std::uint16_t port,
                                 const std::string& nickname, Receive receive,
                                 Security security, Closed closed) {
    return connect_gameplay(host, port, nickname, std::move(receive), std::move(security), std::move(closed), {});
}

bool MtaSocketTransport::connect_gameplay(const std::string& host, std::uint16_t port,
                                          const std::string& nickname, Receive receive,
                                          Security security, Closed closed, GameplayCallbacks gameplay) {
    close();
    error_.clear();
    if (!codec_ || host.empty() || host.size() > 255 || port == 0 ||
        nickname.empty() || nickname.size() > 24) {
        error_ = "Invalid MTA endpoint or nickname";
        return false;
    }
    receive_ = std::move(receive);
    security_ = std::move(security);
    closed_ = std::move(closed);
    gameplay_ = std::move(gameplay);

    addrinfo hints{};
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_family = AF_UNSPEC;
    addrinfo* raw = nullptr;
    const auto service = std::to_string(port);
    const int lookup = ::getaddrinfo(host.c_str(), service.c_str(), &hints, &raw);
    if (lookup != 0 || !raw) {
        error_ = bounded_error(lookup ? ::gai_strerror(lookup) : "MTA endpoint lookup failed");
        receive_ = {};
        security_ = {};
        closed_ = {};
        gameplay_ = {};
        return false;
    }

    for (auto* address = raw; address; address = address->ai_next) {
        const int descriptor = ::socket(address->ai_family, address->ai_socktype, address->ai_protocol);
        if (descriptor < 0) continue;
        if (::connect(descriptor, address->ai_addr, address->ai_addrlen) != 0) {
            ::close(descriptor);
            continue;
        }
        const int flags = ::fcntl(descriptor, F_GETFL, 0);
        if (flags < 0 || ::fcntl(descriptor, F_SETFL, flags | O_NONBLOCK) != 0) {
            ::close(descriptor);
            continue;
        }
        fd_ = descriptor;
        ++generation_;
        break;
    }
    ::freeaddrinfo(raw);
    if (fd_ < 0) {
        error_ = bounded_error(std::strerror(errno));
        receive_ = {};
        security_ = {};
        closed_ = {};
        gameplay_ = {};
        return false;
    }

    MtaTransport::Bytes datagram;
    bool begun = false;
    try { begun = codec_->begin(host, port, nickname, datagram, error_); }
    catch (...) { error_ = "MTA wire codec failed while opening transport"; }
    if (!begun || !write_datagram(datagram)) {
        if (error_.empty()) error_ = "MTA wire codec rejected connection";
        receive_ = {};
        security_ = {};
        closed_ = {};
        gameplay_ = {};
        if (fd_ >= 0) { ::close(fd_); fd_ = -1; }
        queued_bytes_ = 0;
        return false;
    }
    return true;
}

bool MtaSocketTransport::write_datagram(const MtaTransport::Bytes& datagram) {
    if (fd_ < 0 || datagram.empty() || datagram.size() > kMaxDatagram) {
        error_ = "Invalid MTA datagram";
        return false;
    }
    ssize_t sent;
    do { sent = ::send(fd_, datagram.data(), datagram.size(), 0); }
    while (sent < 0 && errno == EINTR);
    if (sent != static_cast<ssize_t>(datagram.size())) {
        error_ = bounded_error(sent < 0 ? std::strerror(errno) : "Incomplete MTA datagram send");
        return false;
    }
    return true;
}

bool MtaSocketTransport::send(Bytes packet) {
    if (fd_ < 0 || !codec_) return false;
    Bytes datagram;
    std::string reason;
    try {
        if (!codec_->encode_client(packet, datagram, reason)) {
            error_ = bounded_error(reason.empty() ? "MTA wire codec rejected packet" : reason);
            return false;
        }
    } catch (...) {
        error_ = "MTA wire codec failed while encoding packet";
        fail(error_);
        return false;
    }
    if (!write_datagram(datagram)) { fail(error_); return false; }
    return true;
}

bool MtaSocketTransport::send_movement(const MtaMovement& movement) {
    if (fd_ < 0 || !codec_) return false;
    Bytes datagram;
    std::string reason;
    try {
        if (!codec_->encode_movement(movement, datagram, reason)) {
            error_ = bounded_error(reason.empty() ? "MTA wire codec rejected movement" : reason);
            return false;
        }
    } catch (...) {
        error_ = "MTA wire codec failed while encoding movement";
        fail(error_);
        return false;
    }
    if (!write_datagram(datagram)) { fail(error_); return false; }
    return true;
}

bool MtaSocketTransport::notify_resources_ready() {
    if (fd_ < 0 || !codec_) return false;
    Bytes datagram;
    std::string reason;
    try {
        if (!codec_->encode_resources_ready(datagram, reason)) {
            error_ = bounded_error(reason.empty() ? "MTA wire codec rejected resource readiness" : reason);
            return false;
        }
    } catch (...) {
        fail("MTA wire codec failed while encoding resource readiness");
        return false;
    }
    if (datagram.empty()) return true;
    if (!write_datagram(datagram)) { fail(error_); return false; }
    return true;
}

void MtaSocketTransport::dispatch(std::vector<MtaWireEvent> events,
                                  std::size_t& remaining_events,
                                  std::size_t& remaining_bytes) noexcept {
    if (events.size() > remaining_events) { fail("MTA wire event limit exceeded"); return; }
    remaining_events -= events.size();
    std::size_t bytes = 0;
    // The codec is trusted to decode one datagram, but its output is still
    // bounded before invoking any host callback. Never reinterpret a generic
    // payload as an authentication challenge.
    for (const auto& event : events) {
        if (event.resources.size() > 4096 || event.players.size() > 4096 ||
            event.bytes.size() > kMaxDatagram) {
            fail("MTA wire event exceeds its bounds"); return;
        }
        bytes += event.bytes.size() + event.players.size() * sizeof(MtaPlayer);
        if (event.local) bytes += sizeof(MtaPlayer);
        for (const auto& item : event.resources) {
            if (item.name.size() > 255 || item.checksum.size() > 256 || item.url.size() > 2048) {
                fail("MTA wire resource metadata exceeds its bounds"); return;
            }
            bytes += sizeof(MtaResourceManifest) + item.name.size() + item.checksum.size() + item.url.size();
        }
        if (bytes > remaining_bytes) { fail("MTA wire event budget exceeded"); return; }
    }
    remaining_bytes -= bytes;
    queued_bytes_ = std::min(kMaxQueuedBytes, queued_bytes_ + bytes);
    const auto generation = generation_;
    for (auto& event : events) {
        // A callback may close or reconnect. Never deliver another event from
        // this connection to a replacement connection's callbacks.
        if (fd_ < 0 || generation_ != generation) break;
        try {
            switch (event.kind) {
            case MtaWireEvent::Kind::challenge:
                if (auto cb = receive_) cb(std::move(event.bytes));
                break;
            case MtaWireEvent::Kind::payload:
                fail("Unsupported undecoded MTA payload");
                break;
            case MtaWireEvent::Kind::security:
                if (auto cb = security_) cb(event.security);
                break;
            case MtaWireEvent::Kind::closed:
                fail("MTA peer closed the transport");
                break;
            case MtaWireEvent::Kind::manifest:
                if (auto cb = gameplay_.manifest) cb(std::move(event.resources));
                else fail("No MTA resource manifest handler");
                break;
            case MtaWireEvent::Kind::spawn:
                if (!event.local) { fail("MTA spawn event has no local player"); break; }
                if (auto cb = gameplay_.spawn) cb(*event.local);
                else fail("No MTA spawn handler");
                break;
            case MtaWireEvent::Kind::roster:
                if (auto cb = gameplay_.roster) cb(std::move(event.players));
                else fail("No MTA roster handler");
                break;
            default:
                fail("Unknown MTA wire event");
                break;
            }
        } catch (...) {
            fail("MTA callback raised an exception");
            break;
        }
    }
    if (generation_ == generation) queued_bytes_ -= std::min(queued_bytes_, bytes);
}

void MtaSocketTransport::pump() noexcept {
    if (fd_ < 0 || !codec_) return;
    std::size_t remaining_events = kMaxEventsPerPump, remaining_bytes = kMaxQueuedBytes;
    const auto generation = generation_;
    for (unsigned count = 0; count < 32 && fd_ >= 0 && generation_ == generation; ++count) {
        pollfd descriptor{fd_, POLLIN, 0};
        const int ready = ::poll(&descriptor, 1, 0);
        if (ready < 0) {
            if (errno == EINTR) return;
            fail("MTA socket poll failed"); return;
        }
        if (!ready) return;
        if (descriptor.revents & (POLLERR | POLLHUP | POLLNVAL)) {
            fail("MTA socket reported peer error"); return;
        }
        if (!(descriptor.revents & POLLIN)) return;
        std::array<std::uint8_t, kMaxDatagram + 1> buffer{};
        ssize_t received;
        do { received = ::recv(fd_, buffer.data(), buffer.size(), MSG_DONTWAIT | MSG_TRUNC); }
        while (received < 0 && errno == EINTR);
        if (received < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) return;
            fail(bounded_error(std::strerror(errno)));
            return;
        }
        if (static_cast<std::size_t>(received) > kMaxDatagram) {
            fail("MTA datagram exceeds the 65,507-byte limit");
            return;
        }
        MtaTransport::Bytes datagram(buffer.begin(), buffer.begin() + received);
        std::vector<MtaWireEvent> events;
        std::string reason;
        try {
            if (!codec_->decode(datagram, events, reason)) {
                fail(bounded_error(reason.empty() ? "Malformed MTA datagram" : reason));
                return;
            }
        } catch (...) {
            fail("MTA wire codec failed while decoding datagram");
            return;
        }
        dispatch(std::move(events), remaining_events, remaining_bytes);
    }
}

void MtaSocketTransport::fail(std::string reason) noexcept {
    if (fd_ < 0 && !closed_) return;
    error_ = bounded_error(reason);
    ++generation_;
    if (fd_ >= 0) { ::close(fd_); fd_ = -1; }
    receive_ = {};
    security_ = {};
    auto closed = std::move(closed_);
    closed_ = {};
    gameplay_ = {};
    queued_bytes_ = 0;
    if (closed) {
        try { closed(); } catch (...) { /* callbacks never escape noexcept */ }
    }
}

void MtaSocketTransport::close() noexcept {
    if (closing_) return;
    closing_ = true;
    fail("MTA transport closed");
    closing_ = false;
}

} // namespace aura
