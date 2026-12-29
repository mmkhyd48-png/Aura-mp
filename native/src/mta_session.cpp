#include "aura/mta_session.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <mutex>
#include <optional>
#include <set>
#include <utility>

namespace aura {
struct MtaClientSession::Download {
    std::mutex mutex;
    std::optional<MtaTransport::Bytes> result;
    std::uint64_t token = 0;
};

MtaClientSession::MtaClientSession(MtaTransport* transport, ResourceTransport* downloads,
                                   Verifier verify, MtaPlayerSink* players)
    : transport_(transport), downloads_(downloads), verify_(std::move(verify)), players_(players) {}

MtaClientSession::~MtaClientSession() { disconnect(); }

bool MtaClientSession::start(const std::string& host, std::uint16_t port, std::string nickname,
                             Authenticator authenticator, std::uint64_t now_ms) {
    if (!transport_ || host.empty() || host.size() > 255 || !port || nickname.empty() ||
        nickname.size() > 24 || !authenticator) return false;
    disconnect();
    host_ = host;
    port_ = port;
    nickname_ = std::move(nickname);
    authenticator_ = std::move(authenticator);
    last_error_.clear();
    now_ms_ = phase_start_ms_ = now_ms;
    attempt_ = std::make_shared<Attempt>();
    const std::weak_ptr<Attempt> active = attempt_;
    state_ = MtaState::connecting;
    bool connected = false;
    try {
        connected = transport_->connect_gameplay(host_, port_, nickname_, [this, active](MtaTransport::Bytes bytes) {
            if (!active.expired()) receive_challenge(std::move(bytes));
        }, [this, active](MtaSecurityEvent event) {
            if (!active.expired()) security_event(event);
        }, [this, active] {
            if (!active.expired()) {
                const auto* reason = transport_->error();
                finish(MtaState::disconnected, false, reason && *reason ? nullptr : "MTA peer closed the transport");
            }
        }, {
            [this, active](std::vector<MtaResourceManifest> items) {
                if (active.expired()) return;
                if (state_ != MtaState::loading_resources)
                    finish(MtaState::failed, true, "Unexpected MTA resource manifest");
                else resource_manifest(std::move(items));
            },
            [this, active](MtaPlayer local) {
                if (active.expired()) return;
                // Only an explicit decoded spawn after both security verdicts
                // and verified resources can admit the local player.
                if (!readiness_notified_ || !spawned(local))
                    finish(MtaState::failed, true, "Unexpected or invalid MTA spawn");
            },
            [this, active](std::vector<MtaPlayer> roster) {
                if (!active.expired() && !update_players(roster))
                    finish(MtaState::failed, true, "Unexpected or invalid MTA player roster");
            }
        });
    } catch (...) {
        if (!active.expired()) finish(MtaState::failed, true, "MTA transport connect exception");
        return false;
    }
    // The adapter may deliver a challenge or a close synchronously in connect.
    if (active.expired()) return false;
    if (!connected) { finish(MtaState::failed, true); return false; }
    if (state_ == MtaState::connecting) state_ = MtaState::authenticating;
    return true;
}

void MtaClientSession::receive_challenge(MtaTransport::Bytes challenge) {
    if (state_ != MtaState::connecting && state_ != MtaState::authenticating) return;
    state_ = MtaState::authenticating;
    responded_ = login_accepted_ = integrity_accepted_ = false;
    if (challenge.empty() || challenge.size() > 4096) { finish(MtaState::failed, true, "Invalid or oversized MTA challenge"); return; }
    try {
        auto response = authenticator_(challenge);
        if (response.empty() || response.size() > 4096) { finish(MtaState::failed, true, "Authenticator returned an invalid MTA response"); return; }
        responded_ = true;
        if (!transport_->send(std::move(response)) && attempt_) finish(MtaState::failed);
    } catch (...) { finish(MtaState::failed, true, "MTA authenticator exception"); }
}

void MtaClientSession::security_event(MtaSecurityEvent event) {
    // A denial also invalidates a session that was previously admitted.
    if (event == MtaSecurityEvent::login_denied || event == MtaSecurityEvent::integrity_denied) {
        finish(MtaState::failed, true, event == MtaSecurityEvent::login_denied
            ? "MTA login was denied" : "MTA integrity was denied");
        return;
    }
    if (state_ != MtaState::authenticating || !responded_) return;
    if (event == MtaSecurityEvent::login_accepted) login_accepted_ = true;
    if (event == MtaSecurityEvent::integrity_accepted) integrity_accepted_ = true;
    if (!login_accepted_ || !integrity_accepted_) return;
    state_ = MtaState::loading_resources;
    phase_start_ms_ = now_ms_;
}

void MtaClientSession::resource_manifest(std::vector<MtaResourceManifest> resources) {
    if (state_ != MtaState::loading_resources) return;
    if (manifest_received_ || resources.size() > 4096 || (!resources.empty() && (!downloads_ || !verify_))) {
        finish(MtaState::failed, true, "Invalid MTA resource manifest");
        return;
    }
    // Aura host limits, independent of the eventual network encoding.
    constexpr std::uint64_t budget = 64u * 1024u * 1024u;
    std::uint64_t total = 0;
    std::set<std::string> names;
    for (const auto& item : resources) {
        total += item.size;
        if (!item.size || total > budget || item.name.empty() || item.name.size() > 255 ||
            item.checksum.empty() || item.checksum.size() > 256 || item.url.empty() ||
            item.url.size() > 2048 || !names.insert(item.name).second) {
            finish(MtaState::failed);
            return;
        }
    }
    manifest_received_ = true;
    resources_ = std::move(resources);
    script_started_.assign(resources_.size(), false);
    phase_start_ms_ = now_ms_;
    try { fetch_next(); } catch (...) { finish(MtaState::failed, true, "MTA resource scheduling failed"); }
}

// ResourceTransport owns its temporary file. Consume it in the completion and
// publish only verified bytes to the session thread.
static MtaTransport::Bytes verified_bytes(const ResourceResult& result, const MtaResourceManifest& item,
                                          const MtaClientSession::Verifier& verify) {
    if (!result.ok || result.path.empty()) return {};
    std::ifstream in(result.path, std::ios::binary | std::ios::ate);
    if (!in || in.tellg() != std::streamoff(item.size)) return {};
    in.seekg(0);
    MtaTransport::Bytes bytes(item.size);
    if (!in.read(reinterpret_cast<char*>(bytes.data()), item.size) || !verify(item, bytes)) return {};
    return bytes;
}

void MtaClientSession::notify_resources_ready() {
    if (state_ != MtaState::loading_resources || !resources_ready() || readiness_notified_) return;
    // Set before invoking the adapter, as in-process adapters may deliver
    // the server's spawn synchronously from the readiness response.
    readiness_notified_ = true;
    try {
        if (!transport_->notify_resources_ready() && attempt_)
            finish(MtaState::failed, true, "MTA resource readiness notification failed");
    } catch (...) {
        if (attempt_) finish(MtaState::failed, true, "MTA resource readiness notification exception");
    }
}

void MtaClientSession::fetch_next() {
    if (resources_ready()) { notify_resources_ready(); return; }
    const auto& item = resources_[verified_.size()];
    auto job = std::make_shared<Download>();
    pending_ = job;
    const std::weak_ptr<Download> weak = job;
    job->token = downloads_->fetch({item.url, 0, item.size}, [weak, item, verify = verify_](ResourceResult result) {
        auto pending = weak.lock();
        if (!pending) return;
        MtaTransport::Bytes bytes;
        try { bytes = verified_bytes(result, item, verify); } catch (...) { bytes.clear(); }
        std::lock_guard<std::mutex> lock(pending->mutex);
        if (!pending->result) pending->result = std::move(bytes);
    });
    if (pending_ != job) {
        if (job->token) downloads_->cancel(job->token);
    } else if (!job->token) finish(MtaState::failed, true, "MTA resource transport rejected the request");
}

void MtaClientSession::tick(std::uint64_t now_ms) noexcept {
    // Use the current monotonic timestamp for callbacks delivered by pump.
    // Do not admit an approval received after the deadline.
    if (now_ms < now_ms_) return;
    now_ms_ = now_ms;
    const auto elapsed = now_ms_ - phase_start_ms_;
    if ((state_ == MtaState::authenticating && elapsed >= 10000) ||
        (state_ == MtaState::loading_resources && elapsed >= 30000)) {
        finish(MtaState::failed, true, state_ == MtaState::authenticating
            ? "MTA authentication timed out" : "MTA resource loading timed out");
        return;
    }
    // A socket-backed adapter only polls on the host/session thread.
    if (transport_ && attempt_) {
        try { transport_->pump(); } catch (...) { finish(MtaState::failed, true, "MTA transport pump exception"); return; }
    }
    if (!pending_) return;
    MtaTransport::Bytes bytes;
    {
        std::lock_guard<std::mutex> lock(pending_->mutex);
        if (!pending_->result) return;
        bytes = std::move(*pending_->result);
    }
    pending_.reset();
    if (bytes.empty()) { finish(MtaState::failed, true, "MTA resource verification failed"); return; }
    try {
        verified_.push_back(std::move(bytes));
        phase_start_ms_ = now_ms_;
        fetch_next();
    } catch (...) { finish(MtaState::failed, true, "MTA resource completion failed"); }
}

const MtaTransport::Bytes* MtaClientSession::resource(std::size_t index) const noexcept {
    return resources_ready() && index < verified_.size() ? &verified_[index] : nullptr;
}

bool MtaClientSession::spawned() noexcept {
    if (players_ || state_ != MtaState::loading_resources || !resources_ready() || !readiness_notified_) return false;
    state_ = MtaState::spawned;
    last_error_.clear();
    return true;
}

bool MtaClientSession::spawned(const MtaPlayer& local) {
    if (!players_ || state_ != MtaState::loading_resources || !resources_ready() ||
        !readiness_notified_ || !players_->spawn(local)) return false;
    state_ = MtaState::spawned;
    last_error_.clear();
    return true;
}

bool MtaClientSession::update_players(const std::vector<MtaPlayer>& roster) {
    return state_ == MtaState::spawned && players_ && players_->replace(roster);
}

bool MtaClientSession::send_movement(const MtaMovement& movement) {
    if (state_ != MtaState::spawned) return false;
    switch (movement.mode) {
        case MtaMovement::Mode::on_foot:
            if (movement.vehicle || movement.seat) return false;
            break;
        case MtaMovement::Mode::driver:
            if (!movement.vehicle || movement.seat) return false;
            break;
        case MtaMovement::Mode::passenger:
            if (!movement.vehicle || !movement.seat) return false;
            break;
        default: return false;
    }
    auto finite = [](double value) { return std::isfinite(value); };
    if (!std::all_of(movement.position.begin(), movement.position.end(), finite) ||
        !std::all_of(movement.velocity.begin(), movement.velocity.end(), finite) ||
        !finite(movement.yaw) || !(std::abs(movement.strafe) <= 1) ||
        !(std::abs(movement.forward) <= 1)) return false;
    try {
        if (transport_->send_movement(movement)) return state_ == MtaState::spawned;
    } catch (...) { /* Treat transport errors as disconnects. */ }
    if (attempt_) finish(MtaState::failed, true, "MTA movement send failed");
    return false;
}

#ifndef AURA_MTA_LUA
MtaScriptResult MtaClientSession::run_client_script(std::size_t) {
    return {MtaScriptStatus::unavailable, {}};
}
#endif

void MtaClientSession::finish(MtaState state, bool close, const char* reason) noexcept {
    if (reason && *reason) last_error_ = reason;
    else if (transport_ && transport_->error() && *transport_->error()) last_error_ = transport_->error();
    else if (state == MtaState::disconnected && last_error_.empty()) last_error_ = "MTA disconnected";
    const bool active = bool(attempt_);
    attempt_.reset();
    if (state_ == MtaState::spawned && players_) players_->clear();
    state_ = state;
    const auto token = pending_ ? pending_->token : 0;
    pending_.reset();
    if (token) {
        try { downloads_->cancel(token); } catch (...) { /* late callbacks already detached */ }
    }
    if (active && close) transport_->close();
    verified_.clear();
    script_started_.clear();
    login_accepted_ = integrity_accepted_ = false;
    resources_.clear();
    manifest_received_ = responded_ = readiness_notified_ = false;
    authenticator_ = {};
}

void MtaClientSession::disconnect() noexcept { finish(MtaState::disconnected, true, "MTA disconnected by host"); }
}
