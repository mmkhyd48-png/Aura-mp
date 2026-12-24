#include "aura/mta_security_providers.hpp"
#include "aura/mta_wire_codec.hpp"

#include <arpa/inet.h>
#include <atomic>
#include <chrono>
#include <netinet/in.h>
#include <stdexcept>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

using namespace aura;

static void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

static void test_providers_unit() {
    TokenChallengeAuthProvider auth("0123456789abcdef0123456789abcdef");
    const MtaTransport::Bytes challenge = {0xDE, 0xAD, 0xBE, 0xEF};
    const auto r = auth.respond("Aura", challenge);
    check(r.ok && r.response.size() == 32, "auth response generated");
    const MtaTransport::Bytes expected = {0x63, 0x33, 0x64, 0xB7, 0x9A, 0x92, 0x80, 0x92, 0x41, 0xF2, 0x8A, 0x20, 0xB1, 0x1D, 0x88, 0x7C, 0xB9, 0xB7, 0xCE, 0x3D, 0x34, 0x77, 0xAF, 0xF8, 0xCD, 0xFE, 0xB3, 0xFF, 0xE8, 0x5E, 0xC2, 0xC5};
    check(r.response == expected, "independent HMAC-SHA-256 vector");
    check(TokenChallengeAuthProvider::verify_response("0123456789abcdef0123456789abcdef", "Aura", challenge, r.response),
          "auth response verifies with matching secret");
    check(!TokenChallengeAuthProvider::verify_response("1123456789abcdef0123456789abcdef", "Aura", challenge, r.response),
          "auth response rejected with wrong secret");
    check(!TokenChallengeAuthProvider::verify_response("0123456789abcdef0123456789abcdef", "Other", challenge, r.response),
          "auth response rejected with wrong nickname");

    check(!TokenChallengeAuthProvider::verify_response("0123456789abcdef0123456789abcdef", "Aura", {1, 2}, r.response),
          "changed challenge rejected");
    auto tampered = r.response;
    tampered[0] ^= 1;
    check(!TokenChallengeAuthProvider::verify_response("0123456789abcdef0123456789abcdef", "Aura", challenge, tampered),
          "tampered proof rejected");
    TokenChallengeAuthProvider weak_secret("short");
    check(!weak_secret.respond("Aura", challenge).ok, "short secret rejected");
    TokenChallengeAuthProvider empty_secret("");
    check(!empty_secret.respond("Aura", challenge).ok, "empty secret rejected");

    ManifestIntegrityProvider integrity("aura-0.1.0");
    MtaResourceManifest entry;
    entry.name = "main.lua";
    entry.size = 128;
    entry.checksum = "abc123";
    const auto ok_res = integrity.verify("aura-0.1.0", {entry});
    check(ok_res.ok && ok_res.manifest_crc32 != 0, "valid manifest accepted");
    check(!integrity.verify("aura-9.9.9", {entry}).ok, "mismatched build_id rejected");

    check(!integrity.verify("aura-0.1.0", {entry, entry}).ok, "duplicate resource rejected");
    auto changed = entry;
    changed.client_script = true;
    check(integrity.verify("aura-0.1.0", {changed}).manifest_crc32 != ok_res.manifest_crc32, "script flag covered by diagnostic");
    changed.checksum.clear();
    check(!integrity.verify("aura-0.1.0", {changed}).ok, "empty checksum rejected");

    MtaResourceManifest bad_entry;
    bad_entry.name = "empty.lua";
    bad_entry.size = 0;
    check(!integrity.verify("aura-0.1.0", {bad_entry}).ok, "zero-size manifest entry rejected");
}

struct AuthorizedTestServer {
    int fd = -1;
    std::uint16_t port = 0;
    std::string secret = "fixture-only-aura-key-32-bytes-123";
    std::thread worker;
    std::atomic<bool> auth_verified{false};
    std::atomic<bool> saw_movement{false};

    AuthorizedTestServer() {
        fd = ::socket(AF_INET, SOCK_DGRAM, 0);
        check(fd >= 0, "server socket");
        timeval timeout{2, 0};
        check(::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0, "receive timeout");
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = 0;
        check(::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0, "server bind");
        socklen_t len = sizeof(addr);
        check(::getsockname(fd, reinterpret_cast<sockaddr*>(&addr), &len) == 0, "server port");
        port = ntohs(addr.sin_port);
        worker = std::thread([this] { run(); });
    }
    ~AuthorizedTestServer() {
        if (worker.joinable()) worker.join();
        if (fd >= 0) ::close(fd);
    }
    void send_frame(const sockaddr_in& peer, socklen_t len, MtaWireFrameKind kind,
                    std::uint32_t seq, std::uint32_t ack, const MtaTransport::Bytes& payload) {
        MtaTransport::Bytes out;
        std::string err;
        if (AuraMtaWireCodec::encode_frame(kind, seq, ack, payload, out, err)) {
            ::sendto(fd, out.data(), out.size(), 0, reinterpret_cast<const sockaddr*>(&peer), len);
        }
    }
    void run() {
        std::uint8_t buf[2048]{};
        sockaddr_in peer{};
        socklen_t len = sizeof(peer);
        MtaWireFrameKind kind{};
        std::uint32_t seq = 0, ack = 0;
        MtaTransport::Bytes payload;
        std::string err;

        // 1. Expect hello
        auto n = ::recvfrom(fd, buf, sizeof(buf), 0, reinterpret_cast<sockaddr*>(&peer), &len);
        if (n <= 0 || !AuraMtaWireCodec::decode_frame({buf, buf + n}, kind, seq, ack, payload, err) ||
            kind != MtaWireFrameKind::hello || payload.empty()) return;
        const std::size_t nick_len = payload[0];
        if (1 + nick_len > payload.size()) return;
        const std::string nickname(payload.begin() + 1, payload.begin() + 1 + nick_len);

        // 2. Send challenge
        const MtaTransport::Bytes challenge = {0x41, 0x55, 0x52, 0x41, 0x01, 0x02};
        send_frame(peer, len, MtaWireFrameKind::challenge, 1, seq, challenge);

        // 3. Verify keyed auth response
        n = ::recvfrom(fd, buf, sizeof(buf), 0, reinterpret_cast<sockaddr*>(&peer), &len);
        if (n <= 0 || !AuraMtaWireCodec::decode_frame({buf, buf + n}, kind, seq, ack, payload, err) ||
            kind != MtaWireFrameKind::payload) return;
        if (!TokenChallengeAuthProvider::verify_response(secret, nickname, challenge, payload)) {
            send_frame(peer, len, MtaWireFrameKind::security, 2, seq,
                       {static_cast<std::uint8_t>(MtaSecurityEvent::login_denied)});
            return;
        }
        auth_verified = true;
        send_frame(peer, len, MtaWireFrameKind::security, 2, seq,
                   {static_cast<std::uint8_t>(MtaSecurityEvent::login_accepted)});
        send_frame(peer, len, MtaWireFrameKind::security, 3, seq,
                   {static_cast<std::uint8_t>(MtaSecurityEvent::integrity_accepted)});

        // Fixture-only acceptance: these events are NOT MTA Blue attestations.
        // 4. Expect movement snapshot
        n = ::recvfrom(fd, buf, sizeof(buf), 0, reinterpret_cast<sockaddr*>(&peer), &len);
        if (n > 0 && AuraMtaWireCodec::decode_frame({buf, buf + n}, kind, seq, ack, payload, err) &&
            kind == MtaWireFrameKind::movement) {
            saw_movement = true;
        }
    }
};

int main() {
    test_providers_unit();

    AuthorizedTestServer server;
    TokenChallengeAuthProvider auth(server.secret);
    ManifestIntegrityProvider integrity("aura-0.1.0");
    check(integrity.verify("aura-0.1.0", {}).ok, "local build integrity verified");

    auto codec = std::make_shared<AuraMtaWireCodec>();
    auto transport = std::make_shared<MtaSocketTransport>(codec);
    MtaClientSession session(transport.get());
    check(session.start("127.0.0.1", server.port, "Aura",
                        [&auth](const MtaTransport::Bytes& challenge) {
                            return auth.respond("Aura", challenge).response;
                        },
                        0),
          "authorized server session start");

    for (std::uint64_t now = 1; now < 200 && session.state() == MtaState::authenticating; ++now) {
        session.tick(now);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(server.auth_verified, "server verified keyed auth response");
    check(session.state() == MtaState::loading_resources, "session accepted by authorized server");
    session.resource_manifest({});
    check(session.spawned(), "session spawned");
    MtaMovement move;
    move.position = {5, 6, 7};
    check(session.send_movement(move), "movement sent");
    for (int i = 0; i < 50 && !server.saw_movement; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    session.disconnect();
    check(server.saw_movement, "authorized server received movement");
    // The custom test server rejects a different well-sized key; it cannot
    // advance the session to resource loading or spawn.
    AuthorizedTestServer denied;
    TokenChallengeAuthProvider wrong("wrong-key-for-local-fixture-only!");
    auto denied_codec = std::make_shared<AuraMtaWireCodec>();
    auto denied_transport = std::make_shared<MtaSocketTransport>(denied_codec);
    MtaClientSession denied_session(denied_transport.get());
    check(denied_session.start("127.0.0.1", denied.port, "Aura",
                              [&wrong](const MtaTransport::Bytes& challenge) {
                                  return wrong.respond("Aura", challenge).response;
                              }, 0), "denial fixture start");
    for (std::uint64_t now = 1; now < 200 && denied_session.state() == MtaState::authenticating; ++now) {
        denied_session.tick(now);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(denied_session.state() == MtaState::failed, "wrong key fails closed");
    check(denied_session.last_error() == "MTA login was denied", "server denial reached session");
    check(!denied.auth_verified && !denied_session.spawned(), "denied peer never spawns");
    return 0;
}
