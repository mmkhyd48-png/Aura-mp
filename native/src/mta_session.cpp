#include "aura/mta_session.hpp"
#include <utility>

namespace aura {
bool MtaClientSession::start(const std::string& host, std::uint16_t port, std::string nickname, Authenticator authenticator) {
    if (!transport_ || host.empty() || host.size() > 255 || port == 0 || nickname.empty() || nickname.size() > 24 || !authenticator) return false;
    host_ = host; port_ = port; nickname_ = std::move(nickname); authenticator_ = std::move(authenticator); resources_.clear(); state_ = MtaState::connecting; deadline_ms_ = 10000;
    if (!transport_->connect(host_, port_, [this](MtaTransport::Bytes packet) { receive_challenge(std::move(packet)); }, [this] { state_ = MtaState::disconnected; })) { state_ = MtaState::failed; return false; }
    state_ = MtaState::authenticating; return true;
}
void MtaClientSession::receive_challenge(MtaTransport::Bytes challenge) {
    if (state_ != MtaState::authenticating || challenge.empty() || challenge.size() > 4096) { state_ = MtaState::failed; return; }
    const auto response = authenticator_(challenge);
    if (response.empty() || response.size() > 4096 || !transport_->send(response)) state_ = MtaState::failed;
}
void MtaClientSession::authenticated() { if (state_ == MtaState::authenticating) { state_ = MtaState::loading_resources; deadline_ms_ = 30000; } }
void MtaClientSession::resource_manifest(std::vector<MtaResourceManifest> resources) { if (state_ != MtaState::loading_resources) return; if (resources.size() > 4096) { state_ = MtaState::failed; return; } resources_ = std::move(resources); }
void MtaClientSession::tick(std::uint64_t now_ms) noexcept { if ((state_ == MtaState::authenticating || state_ == MtaState::loading_resources) && now_ms >= deadline_ms_) { if (transport_) transport_->close(); state_ = MtaState::failed; resources_.clear(); } }
void MtaClientSession::disconnect() noexcept { if (transport_) transport_->close(); resources_.clear(); deadline_ms_ = 0; state_ = MtaState::disconnected; }
}
