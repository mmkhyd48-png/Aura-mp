#include "aura/mta_wire_codec.hpp"

#include <arpa/inet.h>
#include <atomic>
#include <limits>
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

static void test_codec_unit() {
    AuraMtaWireCodec codec;
    MtaTransport::Bytes dgram;
    std::string err;

    check(!codec.begin("192.0.2.1", 22003, "Aura", dgram, err), "remote endpoint rejected");
    check(codec.begin("127.0.0.1", 22003, "Aura", dgram, err), "begin encodes hello");
    check(codec.next_sequence() == 2, "sequence increments after begin");

    MtaWireFrameKind kind{};
    std::uint32_t seq = 0, ack = 0;
    MtaTransport::Bytes payload;
    check(AuraMtaWireCodec::decode_frame(dgram, kind, seq, ack, payload, err), "decode hello frame");
    check(kind == MtaWireFrameKind::hello && seq == 1 && ack == 0, "hello header matches");

    // Corrupt a byte -> CRC32 must reject
    auto bad = dgram;
    bad[5] ^= 0xFF;
    check(!AuraMtaWireCodec::decode_frame(bad, kind, seq, ack, payload, err), "corrupted frame rejected");
    check(err == "MTA frame checksum mismatch", "checksum error message");

    // Movement encoding
    MtaMovement move;
    move.mode = MtaMovement::Mode::driver;
    move.vehicle = 411;
    move.position = {10.0, 20.0, 30.0};
    move.jump = true;
    check(codec.encode_movement(move, dgram, err), "movement encoded");
    check(AuraMtaWireCodec::decode_frame(dgram, kind, seq, ack, payload, err), "movement frame decoded");
    check(kind == MtaWireFrameKind::movement && seq == 2, "movement header matches");

    const auto next = codec.next_sequence();
    move.position[0] = std::numeric_limits<double>::max();
    check(!codec.encode_movement(move, dgram, err) && codec.next_sequence() == next, "float overflow rejected without advancing sequence");

    // Oversized payload rejected
    MtaTransport::Bytes huge(AuraMtaWireCodec::kMaxPayload + 1, 0x42);
    check(!codec.encode_client(huge, dgram, err) && codec.next_sequence() == next, "oversized payload rejected without advancing sequence");

    // Invalid security payload rejected
    MtaTransport::Bytes bad_sec;
    check(AuraMtaWireCodec::encode_frame(MtaWireFrameKind::security, 10, 0, {99}, bad_sec, err),
          "encode bad security fixture");
    std::vector<MtaWireEvent> events;
    check(!codec.decode(bad_sec, events, err), "invalid security event rejected");

    // Valid challenge updates last_ack_
    MtaTransport::Bytes challenge_frame;
    check(AuraMtaWireCodec::encode_frame(MtaWireFrameKind::challenge, 7, 1, {0xAA, 0xBB}, challenge_frame, err),
          "encode challenge");
    check(codec.decode(challenge_frame, events, err), "decode challenge");
    check(codec.last_ack() == 7, "last_ack tracks server sequence");
    check(events.size() == 1 && events[0].kind == MtaWireEvent::Kind::challenge, "challenge event emitted");
    check(!codec.decode(challenge_frame, events, err) && events.size() == 1, "replayed frame rejected");
    auto old_version = challenge_frame;
    old_version[4] = 1;
    check(!codec.decode(old_version, events, err), "legacy insecure framing rejected");
    check(AuraMtaWireCodec::encode_frame(MtaWireFrameKind::security, 8, next + 1, {0}, bad_sec, err), "future ack fixture");
    check(!codec.decode(bad_sec, events, err), "unsent acknowledgement rejected");
}

struct WireLoopbackServer {
    int fd = -1;
    std::uint16_t port = 0;
    std::thread worker;
    std::atomic<bool> saw_movement{false};

    WireLoopbackServer() {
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
    ~WireLoopbackServer() {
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

        auto n = ::recvfrom(fd, buf, sizeof(buf), 0, reinterpret_cast<sockaddr*>(&peer), &len);
        if (n <= 0) return;
        if (!AuraMtaWireCodec::decode_frame({buf, buf + n}, kind, seq, ack, payload, err) ||
            kind != MtaWireFrameKind::hello) return;

        send_frame(peer, len, MtaWireFrameKind::challenge, 1, seq, {0x11, 0x22});

        n = ::recvfrom(fd, buf, sizeof(buf), 0, reinterpret_cast<sockaddr*>(&peer), &len);
        if (n <= 0) return;
        if (!AuraMtaWireCodec::decode_frame({buf, buf + n}, kind, seq, ack, payload, err) ||
            kind != MtaWireFrameKind::payload) return;

        send_frame(peer, len, MtaWireFrameKind::security, 2, seq,
                   {static_cast<std::uint8_t>(MtaSecurityEvent::login_accepted)});
        send_frame(peer, len, MtaWireFrameKind::security, 3, seq,
                   {static_cast<std::uint8_t>(MtaSecurityEvent::integrity_accepted)});

        n = ::recvfrom(fd, buf, sizeof(buf), 0, reinterpret_cast<sockaddr*>(&peer), &len);
        if (n > 0 && AuraMtaWireCodec::decode_frame({buf, buf + n}, kind, seq, ack, payload, err) &&
            kind == MtaWireFrameKind::movement) {
            saw_movement = true;
        }
    }
};

int main() {
    test_codec_unit();

    WireLoopbackServer server;
    auto codec = std::make_shared<AuraMtaWireCodec>();
    auto transport = std::make_shared<MtaSocketTransport>(codec);
    MtaClientSession session(transport.get());
    check(session.start("127.0.0.1", server.port, "Aura",
                        [](const MtaTransport::Bytes&) { return MtaTransport::Bytes{0xCA}; }, 0),
          "wire codec session start");

    for (std::uint64_t now = 1; now < 200 && session.state() == MtaState::authenticating; ++now) {
        session.tick(now);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(session.state() == MtaState::loading_resources, "authenticated via AuraMtaWireCodec");
    session.resource_manifest({});
    check(session.spawned(), "spawned after empty manifest");
    MtaMovement move;
    move.position = {1, 2, 3};
    check(session.send_movement(move), "movement sent");
    for (int i = 0; i < 50 && !server.saw_movement; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    session.disconnect();
    check(server.saw_movement, "loopback server decoded movement frame");
    return 0;
}
