#pragma once
#include "aura/resource_transport.hpp"
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace aura {
enum class MtaState : std::uint8_t { disconnected, connecting, authenticating, loading_resources, spawned, failed };
// Decoded adapter data, not a wire layout. The adapter supplies the download
// URL and digest algorithm. Resource names are never used as filesystem paths.
struct MtaResourceManifest {
    std::string name, checksum;
    std::uint32_t size = 0;
    std::string url;
    bool client_script = false;
};

enum class MtaScriptStatus { unavailable, denied, failed, completed };
struct MtaScriptResult {
    MtaScriptStatus status;
    std::vector<std::string> chat;
};

struct MtaPlayer {
    std::uint16_t id;
    std::array<double, 3> position;
    float yaw_radians;
    std::uint32_t model;
    std::uint8_t interior;
    std::uint16_t dimension;
};

class MtaPlayerSink {
public:
    virtual ~MtaPlayerSink() = default;
    virtual bool spawn(const MtaPlayer& local) = 0;
    virtual bool replace(const std::vector<MtaPlayer>& roster) = 0;
    virtual void clear() noexcept = 0;
};

// Engine units and radians. Only the platform transport encodes wire packets.
struct MtaMovement {
    enum class Mode { on_foot, driver, passenger };
    Mode mode = Mode::on_foot;
    std::uint32_t vehicle = 0;
    std::uint8_t seat = 0;
    std::array<double, 3> position{}, velocity{};
    double yaw = 0, strafe = 0, forward = 0;
    bool jump = false, sprint = false, crouch = false;
};

enum class MtaSecurityEvent { login_accepted, integrity_accepted, login_denied, integrity_denied };

// The transport must serialize these callbacks on the session thread.
// ResourceTransport completions may run on other threads.
class MtaTransport {
public:
    using Bytes = std::vector<std::uint8_t>;
    using Receive = std::function<void(Bytes)>;
    using Security = std::function<void(MtaSecurityEvent)>;
    using Closed = std::function<void()>;
    // Typed, already decoded server events. These are not raw MTA packets;
    // an authorized adapter is responsible for network authentication and
    // converting element coordinates/IDs to the engine representation.
    struct GameplayCallbacks {
        std::function<void(std::vector<MtaResourceManifest>)> manifest;
        std::function<void(MtaPlayer)> spawn;
        std::function<void(std::vector<MtaPlayer>)> roster;
    };
    virtual ~MtaTransport() = default;
    virtual bool connect(const std::string& host, std::uint16_t port, const std::string& nickname,
                         Receive receive, Security security, Closed closed) = 0;
    // Existing in-process adapters remain source-compatible. A wire-backed
    // adapter should override this and use the callbacks rather than asking
    // the host to manually advance the session.
    virtual bool connect_gameplay(const std::string& host, std::uint16_t port,
                                  const std::string& nickname, Receive receive,
                                  Security security, Closed closed, GameplayCallbacks) {
        return connect(host, port, nickname, std::move(receive), std::move(security), std::move(closed));
    }
    virtual bool send(Bytes packet) = 0;
    // Called once after the explicit manifest and every requested resource
    // have passed verification; the adapter may send a protocol-specific
    // readiness message. It must not substitute login or integrity approval.
    virtual bool notify_resources_ready() { return true; }
    virtual bool send_movement(const MtaMovement& movement) = 0;
    // Polls a platform transport and delivers decoded callbacks on the caller's
    // thread.  The default is intentionally a no-op so existing injected
    // adapters remain source compatible.
    virtual void pump() noexcept {}
    // Optional, sanitized transport diagnostic.  Existing adapters may return
    // an empty string; credentials and challenge bytes must never be included.
    virtual const char* error() const noexcept { return ""; }
    virtual void close() noexcept = 0;
};

class MtaClientSession {
public:
    using Authenticator = std::function<MtaTransport::Bytes(const MtaTransport::Bytes&)>;
    // Runs on the resource completion thread. Capture owned data only.
    using Verifier = std::function<bool(const MtaResourceManifest&, const MtaTransport::Bytes&)>;
    // Borrowed adapters must outlive the session.
    explicit MtaClientSession(MtaTransport* transport = nullptr, ResourceTransport* downloads = nullptr,
                              Verifier verify = {}, MtaPlayerSink* players = nullptr);
    ~MtaClientSession();
    MtaClientSession(const MtaClientSession&) = delete;
    MtaClientSession& operator=(const MtaClientSession&) = delete;
    bool start(const std::string& host, std::uint16_t port, std::string nickname,
               Authenticator authenticator, std::uint64_t now_ms = 0);
    void receive_challenge(MtaTransport::Bytes challenge);
    void tick(std::uint64_t now_ms) noexcept;
    bool send_movement(const MtaMovement& movement);
    MtaScriptResult run_client_script(std::size_t index);
    void resource_manifest(std::vector<MtaResourceManifest> resources);
    bool spawned() noexcept;
    bool spawned(const MtaPlayer& local);
    bool update_players(const std::vector<MtaPlayer>& roster);
    bool resources_ready() const noexcept { return manifest_received_ && verified_.size() == resources_.size(); }
    const MtaTransport::Bytes* resource(std::size_t index) const noexcept;
    void disconnect() noexcept;
    MtaState state() const noexcept { return state_; }
    const std::string& last_error() const noexcept { return last_error_; }
    const std::string& nickname() const noexcept { return nickname_; }
    const std::vector<MtaResourceManifest>& resources() const noexcept { return resources_; }
private:
    struct Download;
    void security_event(MtaSecurityEvent event);
    void fetch_next();
    void notify_resources_ready();
    void finish(MtaState state, bool close = true, const char* reason = nullptr) noexcept;
    MtaTransport* transport_ = nullptr;
    ResourceTransport* downloads_;
    Verifier verify_;
    MtaPlayerSink* players_;
    struct Attempt {};
    std::shared_ptr<Attempt> attempt_;
    std::shared_ptr<Download> pending_;
    Authenticator authenticator_;
    MtaState state_ = MtaState::disconnected;
    std::string host_, nickname_;
    std::uint16_t port_ = 0;
    std::vector<MtaResourceManifest> resources_;
    std::vector<MtaTransport::Bytes> verified_;
    std::vector<bool> script_started_;
    bool login_accepted_ = false, integrity_accepted_ = false;
    bool manifest_received_ = false, responded_ = false, readiness_notified_ = false;
    std::uint64_t now_ms_ = 0, phase_start_ms_ = 0;
    std::string last_error_;
};
}
