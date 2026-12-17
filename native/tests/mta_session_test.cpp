#include "aura/gameplay_session.hpp"
#include <filesystem>
#include <fstream>
#include <limits>
#include <random>
#include <stdexcept>

using namespace aura;
namespace fs = std::filesystem;

static void check(bool ok, const char* reason) {
    if (!ok) throw std::runtime_error(reason);
}

struct Transport final : MtaTransport {
    Receive receive;
    Closed closed;
    bool connected = false, sent = false;
    bool connect(const std::string&, std::uint16_t, Receive r, Closed c) override {
        receive = std::move(r);
        closed = std::move(c);
        connected = true;
        sent = false;
        receive({7, 8}); // Synchronous delivery from a local adapter.
        return true;
    }
    bool send(Bytes packet) override { return sent = packet == Bytes{7, 42}; }
    void close() noexcept override { connected = false; closed(); }
};

struct Downloads final : ResourceTransport {
    std::vector<Completion> jobs;
    std::uint64_t cancelled = 0;
    std::uint64_t fetch(ResourceRequest request, Completion done) override {
        check(request.expected_size == 3 && request.url == "https://fixture.invalid/data", "request metadata");
        jobs.push_back(std::move(done));
        return jobs.size();
    }
    void cancel(std::uint64_t token) override { cancelled = token; }
};

struct Fixture {
    fs::path root = fs::temp_directory_path() / ("aura-mta-" + std::to_string(std::random_device{}()));
    Fixture() {
        check(fs::create_directory(root), "fixture directory");
        std::ofstream(root / "map.ide") << "objs\n1, Test, Paint, 100, 0\nend\n";
        std::ofstream(root / "map.ipl") << "inst\n1, Test, 1, 1000, 0, 0, 0, 0, 0, 1, -1\nend\n";
        std::ofstream(root / "map.img", std::ios::binary).write("VER2\0\0\0\0", 8);
        std::ofstream(root / "map.col").put('\n'); // No placements in the initial interior.
    }
    ResourceResult file(const std::string& bytes) {
        const auto path = root / "data";
        std::ofstream(path, std::ios::binary) << bytes;
        return {true, path.string(), 0, 3};
    }
    ~Fixture() { std::error_code ignored; fs::remove_all(root, ignored); }
};

static auto respond = [](const auto& challenge) { return MtaTransport::Bytes{challenge.front(), 42}; };
// Fixture-only checksum. No assumption about an MTA server's digest algorithm.
static auto verify = [](const MtaResourceManifest& item, const MtaTransport::Bytes& bytes) {
    return item.checksum == std::to_string(resource_crc32(bytes.data(), bytes.size()));
};
static MtaResourceManifest item(std::string name) {
    return {name, std::to_string(resource_crc32("abc", 3)), 3, "https://fixture.invalid/data"};
}

static void lifecycle(Fixture& fixture) {
    Transport net;
    Downloads files;
    MtaClientSession session(&net, &files, verify);
    auto start = [&] {
        check(session.start("local.test", 22003, "Aura", respond, 90000) && net.sent, "MTA start");
        check(!session.spawned(), "premature spawn during authentication");
    };
    start();
    net.receive(MtaTransport::Bytes(4097));
    check(session.state() == MtaState::failed && !net.connected, "oversized challenge");
    start();
    session.tick(99999);
    check(session.state() == MtaState::authenticating, "absolute timeout");
    session.tick(100000);
    check(session.state() == MtaState::failed && !net.connected, "auth timeout");
    start();
    session.authenticated();
    session.resource_manifest({item("a"), item("a")});
    check(session.state() == MtaState::failed && files.jobs.empty(), "duplicate manifest entries");
    start();
    session.tick(95000);
    session.authenticated();
    session.resource_manifest({item("a")});
    session.tick(125000);
    check(session.state() == MtaState::failed && files.cancelled == 1, "resource timeout");
    const auto old_close = net.closed;
    const auto old_receive = net.receive;
    for (auto bad : {"abd", "ab"}) {
        start();
        session.authenticated();
        session.resource_manifest({item("a")});
        files.jobs.front()(fixture.file("abc"));
        old_close();
        old_receive({});
        session.tick(90001);
        check(!session.resources_ready() && session.state() == MtaState::loading_resources, "stale callback");
        files.jobs.back()(fixture.file(bad));
        session.tick(90002);
        check(session.state() == MtaState::failed && !session.resource(0), "corrupt bytes accepted");
    }
    start();
    session.authenticated();
    check(!session.spawned(), "spawn without explicit manifest");
    session.resource_manifest({});
    check(session.spawned(), "empty resource set");
    session.disconnect();
    check(session.state() == MtaState::disconnected && !net.connected, "disconnect");
    start();
    session.authenticated();
    auto oversized = item("big");
    oversized.size = 64u * 1024 * 1024;
    const auto count = files.jobs.size();
    session.resource_manifest({oversized, item("extra")});
    check(session.state() == MtaState::failed && files.jobs.size() == count, "aggregate budget");
    MtaClientSession unverified(&net, &files);
    check(unverified.start("local.test", 22003, "Aura", respond), "unverified start");
    unverified.authenticated();
    unverified.resource_manifest({item("data")});
    check(unverified.state() == MtaState::failed && files.jobs.size() == count, "missing verifier");
}

static void gameplay(Fixture& fixture) {
    auto net = std::make_shared<Transport>();
    auto files = std::make_shared<Downloads>();
    GameplaySession game(fixture.root.string(), {0,0,0}, 0, true);
    auto start = [&] {
        check(game.start_mta(net, files, verify, "local.test", 22003, "Aura", respond), "game adapter");
        auto& session = *game.mta_session();
        session.authenticated();
        session.resource_manifest({item("one"), item("two")});
    };
    start();
    auto& session = *game.mta_session();
    const MtaPlayer local{5, {1,0,3}, 0, 4, 2, 3};
    const MtaPlayer player{17, {2,0,0}, 0, 1, 2, 3};
    check(!session.update_players({player}) && files->jobs.size() == 1, "loading gate");
    files->jobs[0](fixture.file("abc"));
    game.tick(0);
    check(!session.resource(0) && !session.spawned(local) && files->jobs.size() == 2, "partial manifest leaked");
    files->jobs[1](fixture.file("abc"));
    game.tick(0);
    auto invalid = local;
    invalid.yaw_radians = std::numeric_limits<float>::infinity();
    check(!session.spawned(invalid) && game.interior() == 0, "invalid spawn changed interior");
    check(session.spawned(local) && session.resource(1) && session.resource(1)->size() == 3, "verified spawn");
    check(game.player().feet == local.position && game.interior() == 2 && game.virtual_world() == 3,
          "wrong local spawn");
    check(session.update_players({local, player, {18,{2,0,0},0,3,1,3}, {19,{3,0,0},0,4,2,7}}) &&
          game.minimap_markers().size() == 1, "interior or dimension filter");
    auto moved = player;
    moved.position[0] = 4;
    check(session.update_players({moved}), "movement");
    game.tick(0.05);
    auto markers = game.minimap_markers();
    check(markers.size() == 1 && markers[0].x > 2 && markers[0].x < 4, "shared interpolation");
    moved.position[1] = std::numeric_limits<double>::quiet_NaN();
    check(!session.update_players({player, player}) && !session.update_players({moved}) &&
          game.minimap_markers().size() == 1, "invalid roster mutated world");
    check(session.update_players({}) && game.minimap_markers().empty(), "stream out");
    check(session.update_players({player}), "stream in");
    net->closed();
    check(game.minimap_markers().empty() && !session.resource(0), "remote close leaked state");
    game.disconnect_mta();
    start();
    game.disconnect_mta();
    check(!game.mta_session() && files->cancelled == 3, "pending download survived teardown");
    files->jobs.back()(fixture.file("abc"));
    net->closed();
    net->receive({7,8});
}

int main() {
    Fixture fixture;
    lifecycle(fixture);
    gameplay(fixture);
}
