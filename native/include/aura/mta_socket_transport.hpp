#pragma once

#include "aura/mta_session.hpp"
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace aura {

// A wire codec is deliberately separate from the socket.  MTA Blue's CNet
// implementation is provided by an external netc module and is not present in
// Aura; keeping packet construction here would require guessing that module's
// handshake or copying GPL implementation.  A verified, independently
// licensed codec can be supplied without changing GameplaySession.
struct MtaWireEvent {
    enum class Kind : std::uint8_t { challenge, security, payload, closed, manifest, spawn, roster };
    Kind kind = Kind::payload;
    MtaSecurityEvent security = MtaSecurityEvent::login_denied;
    MtaTransport::Bytes bytes;
    std::vector<MtaResourceManifest> resources;
    std::optional<MtaPlayer> local;
    std::vector<MtaPlayer> players;
};

class MtaWireCodec {
public:
    virtual ~MtaWireCodec() = default;

    // Encode the initial datagram.  Returning false must include a bounded,
    // user-safe reason in error (never credentials or tokens).
    virtual bool begin(const std::string& host, std::uint16_t port,
                       const std::string& nickname, MtaTransport::Bytes& datagram,
                       std::string& error) = 0;
    virtual bool encode_client(const MtaTransport::Bytes& packet,
                               MtaTransport::Bytes& datagram,
                               std::string& error) = 0;
    virtual bool encode_movement(const MtaMovement& movement,
                                 MtaTransport::Bytes& datagram,
                                 std::string& error) = 0;
    // Optional, verified protocol-specific message after content verification.
    // Empty output means the adapter has no wire acknowledgement to make.
    virtual bool encode_resources_ready(MtaTransport::Bytes& datagram, std::string&) {
        datagram.clear();
        return true;
    }
    // Decode one complete UDP datagram into bounded logical events.  The
    // socket adapter enforces the byte/event limits before invoking callbacks.
    virtual bool decode(const MtaTransport::Bytes& datagram,
                        std::vector<MtaWireEvent>& events,
                        std::string& error) = 0;
};

// Portable connected-UDP host for a verified MTA wire codec.  It owns no
// gameplay state and never invokes callbacks from a worker thread; callers
// invoke pump() from the GameplaySession thread.
class MtaSocketTransport final : public MtaTransport {
public:
    explicit MtaSocketTransport(std::shared_ptr<MtaWireCodec> codec);
    ~MtaSocketTransport() override;
    MtaSocketTransport(const MtaSocketTransport&) = delete;
    MtaSocketTransport& operator=(const MtaSocketTransport&) = delete;

    bool connect(const std::string& host, std::uint16_t port,
                 const std::string& nickname, Receive receive,
                 Security security, Closed closed) override;
    bool connect_gameplay(const std::string& host, std::uint16_t port,
                          const std::string& nickname, Receive receive,
                          Security security, Closed closed, GameplayCallbacks gameplay) override;
    bool send(Bytes packet) override;
    bool notify_resources_ready() override;
    bool send_movement(const MtaMovement& movement) override;
    void pump() noexcept override;
    const char* error() const noexcept override { return error_.c_str(); }
    void close() noexcept override;

    bool connected() const noexcept { return fd_ >= 0; }
    const std::string& last_error() const noexcept { return error_; }
    std::size_t queued_bytes() const noexcept { return queued_bytes_; }

private:
    bool write_datagram(const MtaTransport::Bytes& datagram);
    void fail(std::string reason) noexcept;
    void dispatch(std::vector<MtaWireEvent> events, std::size_t& remaining_events,
                  std::size_t& remaining_bytes) noexcept;

    std::shared_ptr<MtaWireCodec> codec_;
    int fd_ = -1;
    Receive receive_;
    Security security_;
    Closed closed_;
    GameplayCallbacks gameplay_;
    std::string error_;
    std::size_t queued_bytes_ = 0;
    std::uint64_t generation_ = 0;
    bool closing_ = false;
};

} // namespace aura
