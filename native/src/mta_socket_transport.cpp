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
    if (fd_ >= 0) { ::close(fd_); fd_ = -1; }
}

bool MtaSocketTransport::connect(const std::string& host, std::uint16_t port,
                                 const std::string& nickname, Receive receive,
                                 Security security, Closed closed) {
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
        break;
    }
    ::freeaddrinfo(raw);
    if (fd_ < 0) {
        error_ = bounded_error(std::strerror(errno));
        receive_ = {};
        security_ = {};
        closed_ = {};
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

void MtaSocketTransport::dispatch(std::vector<MtaWireEvent> events) noexcept {
    if (events.size() > kMaxEventsPerPump) { fail("MTA wire event limit exceeded"); return; }
    std::size_t bytes = 0;
    for (const auto& event : events) bytes += event.bytes.size();
    if (bytes > kMaxQueuedBytes) { fail("MTA wire event budget exceeded"); return; }
    queued_bytes_ = std::min(kMaxQueuedBytes, queued_bytes_ + bytes);
    for (const auto& event : events) {
        if (fd_ < 0) break;
        try {
            switch (event.kind) {
            case MtaWireEvent::Kind::challenge:
                if (receive_) receive_(event.bytes);
                break;
            case MtaWireEvent::Kind::payload:
                if (receive_) receive_(event.bytes);
                break;
            case MtaWireEvent::Kind::security:
                if (security_) security_(event.security);
                break;
            case MtaWireEvent::Kind::closed:
                fail("MTA peer closed the transport");
                break;
            }
        } catch (...) {
            fail("MTA callback raised an exception");
            break;
        }
        queued_bytes_ -= std::min(queued_bytes_, event.bytes.size());
    }
}

void MtaSocketTransport::pump() noexcept {
    if (fd_ < 0 || !codec_) return;
    for (unsigned count = 0; count < 32 && fd_ >= 0; ++count) {
        pollfd descriptor{fd_, POLLIN, 0};
        const int ready = ::poll(&descriptor, 1, 0);
        if (ready <= 0 || !(descriptor.revents & POLLIN)) return;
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
        dispatch(std::move(events));
    }
}

void MtaSocketTransport::fail(std::string reason) noexcept {
    if (fd_ < 0 && !closed_) return;
    error_ = bounded_error(reason);
    if (fd_ >= 0) { ::close(fd_); fd_ = -1; }
    receive_ = {};
    security_ = {};
    auto closed = std::move(closed_);
    closed_ = {};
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
