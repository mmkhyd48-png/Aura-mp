#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include <cstdint>

namespace aura {
enum class MtaState : std::uint8_t { disconnected, connecting, authenticating, loading_resources, spawned, failed };
struct MtaResourceManifest { std::string name, checksum; std::uint32_t size = 0; };

// Protocol-neutral boundary. MTA wire framing/authentication stays in this
// adapter until an independently licensed, pinned specification is available.
class MtaTransport {
public:
    using Bytes = std::vector<std::uint8_t>;
    using Receive = std::function<void(Bytes)>;
    using Closed = std::function<void()>;
    virtual ~MtaTransport() = default;
    virtual bool connect(const std::string& host, std::uint16_t port, Receive receive, Closed closed) = 0;
    virtual bool send(Bytes packet) = 0;
    virtual void close() noexcept = 0;
};

class MtaClientSession {
public:
    using Authenticator = std::function<MtaTransport::Bytes(const MtaTransport::Bytes&)>;
    explicit MtaClientSession(MtaTransport* transport = nullptr) : transport_(transport) {}
    bool start(const std::string& host, std::uint16_t port, std::string nickname, Authenticator authenticator);
    void receive_challenge(MtaTransport::Bytes challenge);
    void tick(std::uint64_t now_ms) noexcept;
    void authenticated();
    void resource_manifest(std::vector<MtaResourceManifest> resources);
    void spawned() noexcept { if (state_ == MtaState::loading_resources || state_ == MtaState::authenticating) state_ = MtaState::spawned; }
    void disconnect() noexcept;
    MtaState state() const noexcept { return state_; }
    const std::string& nickname() const noexcept { return nickname_; }
    const std::vector<MtaResourceManifest>& resources() const noexcept { return resources_; }
private:
    MtaTransport* transport_ = nullptr;
    Authenticator authenticator_;
    MtaState state_ = MtaState::disconnected;
    std::string host_, nickname_;
    std::uint16_t port_ = 0;
    std::vector<MtaResourceManifest> resources_;
    std::uint64_t deadline_ms_ = 0;
};
}
