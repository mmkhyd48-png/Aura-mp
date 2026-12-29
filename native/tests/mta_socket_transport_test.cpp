// This is Aura's independent loopback test format, NOT stock MTA Blue.
#include "aura/gameplay_session.hpp"
#include "aura/mta_socket_transport.hpp"

#include <arpa/inet.h>
#include <filesystem>
#include <fstream>
#include <limits>
#include <netinet/in.h>
#include <random>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

using namespace aura;
namespace fs = std::filesystem;

static void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
using Bytes = MtaTransport::Bytes;
static const MtaPlayer local{5, {1, 0, 3}, 0, 4, 2, 3};
static const MtaPlayer remote{17, {2, 0, 0}, 0, 1, 2, 3};

class FixtureCodec final : public MtaWireCodec {
public:
    bool allow_readiness = true;
    bool begin(const std::string&, std::uint16_t, const std::string& nickname,
               Bytes& datagram, std::string&) override {
        datagram = {0xA1, static_cast<std::uint8_t>(nickname.size())};
        datagram.insert(datagram.end(), nickname.begin(), nickname.end());
        return true;
    }
    bool encode_client(const Bytes& packet, Bytes& datagram, std::string&) override {
        datagram = {0xA2};
        datagram.insert(datagram.end(), packet.begin(), packet.end());
        return true;
    }
    bool encode_movement(const MtaMovement& movement, Bytes& datagram, std::string&) override {
        datagram = {0xA3, static_cast<std::uint8_t>(movement.mode)};
        return true;
    }
    bool encode_resources_ready(Bytes& datagram, std::string& error) override {
        if (!allow_readiness) { error = "fixture rejected readiness"; return false; }
        datagram = {0xA4};
        return true;
    }
    bool decode(const Bytes& datagram, std::vector<MtaWireEvent>& events, std::string& error) override {
        if (datagram.empty()) { error = "empty fixture datagram"; return false; }
        MtaWireEvent event{};
        switch (datagram[0]) {
        case 0xB1:
            event.kind = MtaWireEvent::Kind::challenge;
            event.bytes.assign(datagram.begin() + 1, datagram.end());
            break;
        case 0xB2:
            if (datagram.size() != 2 || datagram[1] > 3) {
                error = "invalid fixture security event"; return false;
            }
            event.kind = MtaWireEvent::Kind::security;
            event.security = static_cast<MtaSecurityEvent>(datagram[1]);
            break;
        case 0xB3:
            event.kind = MtaWireEvent::Kind::payload;
            event.bytes.assign(datagram.begin() + 1, datagram.end());
            break;
        case 0xB4:
            if (datagram.size() != 2 || datagram[1] > 1) {
                error = "invalid fixture manifest"; return false;
            }
            event.kind = MtaWireEvent::Kind::manifest;
            if (datagram[1]) event.resources.push_back({"script", "fixture-digest", 3, "https://fixture.invalid/script"});
            break;
        case 0xB5:
            event.kind = MtaWireEvent::Kind::spawn;
            event.local = local;
            break;
        case 0xB6:
            if (datagram.size() != 2 || datagram[1] > 2) {
                error = "invalid fixture roster"; return false;
            }
            event.kind = MtaWireEvent::Kind::roster;
            if (datagram[1]) event.players = {local, remote, {18, {2, 0, 0}, 0, 3, 1, 3}};
            if (datagram[1] == 2) event.players.push_back(remote);
            break;
        case 0xB7:
            event.kind = MtaWireEvent::Kind::spawn; // intentionally malformed: no local record
            break;
        case 0xB8:
            event.kind = MtaWireEvent::Kind::security;
            event.security = MtaSecurityEvent::login_accepted;
            events.assign(30, event);
            return true;
        case 0xB9: {
            MtaWireEvent challenge{};
            challenge.kind = MtaWireEvent::Kind::challenge;
            challenge.bytes = {0x11, 0x22};
            event.kind = MtaWireEvent::Kind::security;
            event.security = MtaSecurityEvent::login_accepted;
            events = {std::move(challenge), std::move(event)};
            return true;
        }
        default: error = "unknown fixture datagram"; return false;
        }
        events.push_back(std::move(event));
        return true;
    }
};

struct UdpFixture {
    int fd = -1;
    std::uint16_t port = 0;
    sockaddr_in peer{};
    socklen_t peer_length = sizeof(peer);
    UdpFixture() {
        fd = ::socket(AF_INET, SOCK_DGRAM, 0);
        check(fd >= 0, "fixture socket");
        timeval timeout{2,0};
        check(::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0, "fixture timeout");
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = 0;
        check(::bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0, "fixture bind");
        socklen_t length = sizeof(address);
        check(::getsockname(fd, reinterpret_cast<sockaddr*>(&address), &length) == 0, "fixture port");
        port = ntohs(address.sin_port);
    }
    ~UdpFixture() { if (fd >= 0) ::close(fd); }

    Bytes receive() {
        std::uint8_t buffer[512]{};
        const auto count = ::recvfrom(fd, buffer, sizeof(buffer), 0,
                                     reinterpret_cast<sockaddr*>(&peer), &peer_length);
        check(count > 0, "fixture expected a client message");
        return {buffer, buffer + count};
    }
    bool has_message() {
        std::uint8_t byte{};
        return ::recv(fd, &byte, 1, MSG_DONTWAIT | MSG_PEEK) >= 0;
    }
    void send(Bytes packet) {
        check(::sendto(fd, packet.data(), packet.size(), 0,
                       reinterpret_cast<sockaddr*>(&peer), peer_length) == static_cast<ssize_t>(packet.size()),
              "fixture server send");
    }
    template<typename Tick> void authenticate(Tick tick) {
        check(receive() == Bytes({0xA1, 4, 'A', 'u', 'r', 'a'}), "fixture saw connection");
        send({0xB1, 0x11, 0x22});
        tick();
        check(receive() == Bytes({0xA2, 0xCA}), "fixture saw challenge reply");
        send({0xB2, static_cast<std::uint8_t>(MtaSecurityEvent::login_accepted)});
        send({0xB2, static_cast<std::uint8_t>(MtaSecurityEvent::integrity_accepted)});
        tick();
    }
};
struct Assets {
    fs::path root = fs::temp_directory_path() / ("aura-mta-socket-" + std::to_string(std::random_device{}()));
    Assets() {
        check(fs::create_directory(root), "fixture directory");
        std::ofstream(root / "map.ide") << "objs\n1, Test, Paint, 100, 0\nend\n";
        std::ofstream(root / "map.ipl") << "inst\n1, Test, 1, 1000, 0, 0, 0, 0, 0, 1, -1\nend\n";
        std::ofstream(root / "map.img", std::ios::binary).write("VER2\0\0\0\0", 8);
        const char empty_col[72]={'C','O','L','2',64,0,0,0,'f','i','x','t','u','r','e'};
        std::ofstream(root / "map.col", std::ios::binary).write(empty_col,sizeof(empty_col));
    }
    ~Assets() { std::error_code ignored; fs::remove_all(root, ignored); }
    ResourceResult resource(const char* contents) {
        const auto path = root / "resource";
        std::ofstream(path, std::ios::binary) << contents;
        return {true, path.string(), 0, 3};
    }
};
struct Downloads final : ResourceTransport {
    Completion completion;
    std::uint64_t cancelled = 0;
    std::uint64_t fetch(ResourceRequest request, Completion done) override {
        check(request.url == "https://fixture.invalid/script" && request.expected_size == 3, "fixture resource metadata");
        completion = std::move(done);
        return 1;
    }
    void cancel(std::uint64_t token) override { cancelled = token; }
};
static auto respond = [](const Bytes& challenge) {
    check(challenge == Bytes({0x11, 0x22}), "unexpected authenticator input");
    return Bytes{0xCA};
};
static auto verify = [](const MtaResourceManifest& resource, const Bytes& contents) {
    // Only fixture bytes; no assertion about actual MTA verification formats.
    return resource.checksum == "fixture-digest" && contents == Bytes({'a','b','c'});
};

static void test_gameplay(Assets& assets) {
    UdpFixture fixture;
    auto transport = std::make_shared<MtaSocketTransport>(std::make_shared<FixtureCodec>());
    auto downloads = std::make_shared<Downloads>();
    GameplaySession game(assets.root.string(), {0,0,0}, 0, true);
    check(game.start_mta(transport, downloads, verify, "127.0.0.1", fixture.port, "Aura", respond),
          "gameplay start_mta entry point");
    auto& session = *game.mta_session();
    auto tick = [&] { game.tick(0.01); };
    fixture.authenticate(tick);
    check(session.state() == MtaState::loading_resources && !fixture.has_message(), "security gate");
    fixture.send({0xB4, 1});
    tick();
    check(downloads->completion && !session.resources_ready() && !fixture.has_message(), "download pending; no premature readiness");
    downloads->completion(assets.resource("abc"));
    tick();
    check(session.resources_ready() && session.resource(0)->size() == 3, "verified manifest resource");
    check(fixture.receive() == Bytes({0xA4}), "server received readiness only after verification");
    tick();
    check(!fixture.has_message(), "readiness emitted once");
    fixture.send({0xB5});
    tick();
    check(session.state() == MtaState::spawned && game.local_player_id() == local.id &&
          game.interior() == local.interior && game.virtual_world() == local.dimension,
          "decoded spawn admitted local world player");
    check(fixture.receive() == Bytes({0xA3, 0}), "server received on-foot movement after spawn");
    fixture.send({0xB6, 1});
    tick();
    check(game.remote_player_state(remote.id).has_value() && game.minimap_markers().size() == 1,
          "decoded roster applied and filtered by interior/dimension");
    fixture.send({0xB6, 0});
    tick();
    check(!game.remote_player_state(remote.id), "decoded empty roster streamed out player");
    fixture.send({0xB6, 1});
    tick();
    check(game.remote_player_state(remote.id).has_value(), "streamed back in");
    fixture.send({0xB6, 2});
    tick();
    check(session.state() == MtaState::failed && !transport->connected() &&
          !game.remote_player_state(remote.id) && !session.resource(0), "invalid roster terminated and cleared world");
    game.disconnect_mta();
}

static void test_rejections(Assets& assets) {
    for (int scenario = 0; scenario < 8; ++scenario) {
        UdpFixture fixture;
        auto codec = std::make_shared<FixtureCodec>();
        if (scenario == 7) codec->allow_readiness = false;
        auto transport = std::make_shared<MtaSocketTransport>(codec);
        auto downloads = std::make_shared<Downloads>();
        GameplaySession game(assets.root.string(), {0,0,0}, 0, true);
        int challenges = 0;
        auto auth = [&](const Bytes& bytes) { ++challenges; return respond(bytes); };
        check(game.start_mta(transport, downloads, verify, "127.0.0.1", fixture.port, "Aura", auth), "rejection start");
        auto& session = *game.mta_session();
        auto tick = [&] { game.tick(0.01); };
        if (scenario == 0) {
            fixture.receive();
            fixture.send({0xB4, 1}); // manifest before security approval
            tick();
            check(challenges == 0 && !downloads->completion && session.state() == MtaState::failed,
                  "premature manifest cannot download");
        } else if (scenario == 1) {
            fixture.receive();
            fixture.send({0xB3, 0x11, 0x22}); // generic payload mimicking challenge
            tick();
            check(challenges == 0 && session.last_error() == "Unsupported undecoded MTA payload",
                  "raw payload never reaches authenticator");
        } else {
            fixture.authenticate(tick);
            fixture.send({0xB4, 1});
            tick();
            if (scenario == 2) {
                fixture.send({0xB5}); // resource not verified
                tick();
                check(session.state() == MtaState::failed && downloads->cancelled == 1,
                      "premature spawn rejected");
            } else if (scenario == 3) {
                downloads->completion(assets.resource("bad"));
                tick();
                check(session.state() == MtaState::failed && !fixture.has_message(),
                      "incorrect bytes never trigger readiness");
            } else if (scenario == 4) {
                fixture.send({0xB7});
                tick();
                check(session.last_error() == "MTA spawn event has no local player", "malformed spawn diagnostic");
            } else if (scenario == 5) {
                fixture.send({0xB6, 1});
                tick();
                check(session.state() == MtaState::failed && downloads->cancelled == 1, "premature roster rejected");
            } else if (scenario == 6) {
                fixture.send({0xB4, 1});
                tick();
                check(session.state() == MtaState::failed && downloads->cancelled == 1, "duplicate manifest rejected");
            } else {
                downloads->completion(assets.resource("abc"));
                tick();
                check(session.state() == MtaState::failed && !fixture.has_message(), "readiness encoding failure");
            }
        }
        check(!transport->connected() && session.state() != MtaState::spawned &&
              !game.remote_player_state(remote.id) && !session.resource(0), "failure cannot admit or retain state");
        game.disconnect_mta();
    }
}

static void test_deadline_and_event_budget() {
    {
        UdpFixture fixture;
        auto transport = std::make_shared<MtaSocketTransport>(std::make_shared<FixtureCodec>());
        MtaClientSession session(transport.get());
        check(session.start("127.0.0.1", fixture.port, "Aura", respond, 0), "deadline start");
        fixture.receive();
        fixture.send({0xB1, 0x11, 0x22});
        session.tick(9999);
        check(fixture.receive() == Bytes({0xA2, 0xCA}), "deadline challenge processed before timeout");
        fixture.send({0xB2, static_cast<std::uint8_t>(MtaSecurityEvent::login_accepted)});
        fixture.send({0xB2, static_cast<std::uint8_t>(MtaSecurityEvent::integrity_accepted)});
        session.tick(10000);
        check(session.state() == MtaState::failed && !transport->connected() &&
              session.last_error() == "MTA authentication timed out", "deadline cannot be extended by pending approval");
    }
    {
        UdpFixture fixture;
        auto transport = std::make_shared<MtaSocketTransport>(std::make_shared<FixtureCodec>());
        MtaClientSession session(transport.get());
        check(session.start("127.0.0.1", fixture.port, "Aura", respond, 0), "event budget start");
        fixture.receive();
        // Each datagram is under the limit, but the cumulative batch is not.
        for (int i = 0; i < 5; ++i) fixture.send({0xB8});
        session.tick(1);
        check(!transport->connected() && session.last_error() == "MTA wire event limit exceeded",
              "cumulative decoded-event limit");
    }
}

static void test_reentrant_reconnect() {
    UdpFixture old_peer, new_peer;
    auto codec = std::make_shared<FixtureCodec>();
    MtaSocketTransport transport(codec);
    int old_decisions = 0, new_decisions = 0;
    bool reconnected = false;
    check(transport.connect("127.0.0.1", old_peer.port, "Aura", [&](Bytes) {
        reconnected = transport.connect("127.0.0.1", new_peer.port, "Aura",
            [](Bytes) {}, [&](MtaSecurityEvent) { ++new_decisions; }, [] {});
    }, [&](MtaSecurityEvent) { ++old_decisions; }, [] {}), "initial transport");
    old_peer.receive();
    old_peer.send({0xB9});
    transport.pump();
    check(reconnected && transport.connected() && old_decisions == 0 && new_decisions == 0,
          "old batch must not reach new connection");
    new_peer.receive();
    new_peer.send({0xB2, static_cast<std::uint8_t>(MtaSecurityEvent::login_accepted)});
    transport.pump();
    check(new_decisions == 1, "new batch still delivered");
}

int main() {
    Assets assets;
    test_gameplay(assets);
    test_rejections(assets);
    test_deadline_and_event_budget();
    test_reentrant_reconnect();
    return 0;
}
