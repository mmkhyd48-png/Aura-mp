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
    Security security;
    std::vector<MtaMovement> updates;
    bool allow_send = true;
    bool connected = false, sent = false;
    bool connect(const std::string&, std::uint16_t, const std::string& nickname,
                 Receive r, Security verdict, Closed c) override {
        check(nickname == "Aura", "transport nickname");
        security = std::move(verdict);
        receive = std::move(r);
        closed = std::move(c);
        connected = true;
        sent = false;
        receive({7, 8}); // Synchronous delivery from a local adapter.
        return true;
    }
    bool send(Bytes packet) override { return sent = packet == Bytes{7, 42}; }
    bool send_movement(const MtaMovement& movement) override {
        if (!allow_send) return false;
        updates.push_back(movement);
        return true;
    }
    void approve() {
        security(MtaSecurityEvent::integrity_accepted);
        security(MtaSecurityEvent::login_accepted);
    }
    void close() noexcept override { connected = false; closed(); }
};

struct Downloads final : ResourceTransport {
    std::vector<Completion> jobs;
    std::uint64_t cancelled = 0;
    std::uint64_t fetch(ResourceRequest request, Completion done) override {
        check(request.expected_size && request.url == "https://fixture.invalid/data", "request metadata");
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
        // A valid empty collision record; initial interior needs no triangles.
        const char empty_col[72]={'C','O','L','2',64,0,0,0,'f','i','x','t','u','r','e'};
        std::ofstream(root / "map.col", std::ios::binary).write(empty_col,sizeof(empty_col));
    }
    ResourceResult file(const std::string& bytes) {
        const auto path = root / "data";
        std::ofstream(path, std::ios::binary) << bytes;
        return {true, path.string(), 0, static_cast<std::uint32_t>(bytes.size())};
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
    net.security(MtaSecurityEvent::login_accepted);
    check(session.state() == MtaState::authenticating && !session.send_movement({}), "missing integrity gate");
    net.receive({7, 9});
    net.security(MtaSecurityEvent::integrity_accepted);
    check(session.state() == MtaState::authenticating, "reused approval across challenges");
    const auto old_security = net.security;
    net.security(MtaSecurityEvent::integrity_denied);
    check(session.state() == MtaState::failed && !net.connected, "integrity failure");
    start();
    old_security(MtaSecurityEvent::login_accepted);
    net.security(MtaSecurityEvent::integrity_accepted);
    check(session.state() == MtaState::authenticating, "stale login verdict");
    net.security(MtaSecurityEvent::login_denied);
    check(session.state() == MtaState::failed, "login denied");
    start();
    net.receive(MtaTransport::Bytes(4097));
    check(session.state() == MtaState::failed && !net.connected, "oversized challenge");
    start();
    session.tick(99999);
    check(session.state() == MtaState::authenticating, "absolute timeout");
    session.tick(100000);
    check(session.state() == MtaState::failed && !net.connected, "auth timeout");
    start();
    net.approve();
    session.resource_manifest({item("a"), item("a")});
    check(session.state() == MtaState::failed && files.jobs.empty(), "duplicate manifest entries");
    start();
    session.tick(95000);
    net.approve();
    session.resource_manifest({item("a")});
    session.tick(125000);
    check(session.state() == MtaState::failed && files.cancelled == 1, "resource timeout");
    const auto old_close = net.closed;
    const auto old_receive = net.receive;
    for (auto bad : {"abd", "ab"}) {
        start();
        net.approve();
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
    net.approve();
    check(!session.spawned(), "spawn without explicit manifest");
    session.resource_manifest({});
    check(session.spawned(), "empty resource set");
    session.disconnect();
    check(session.state() == MtaState::disconnected && !net.connected, "disconnect");
    start();
    net.approve();
    auto oversized = item("big");
    oversized.size = 64u * 1024 * 1024;
    const auto count = files.jobs.size();
    session.resource_manifest({oversized, item("extra")});
    check(session.state() == MtaState::failed && files.jobs.size() == count, "aggregate budget");
    MtaClientSession unverified(&net, &files);
    check(unverified.start("local.test", 22003, "Aura", respond), "unverified start");
    net.approve();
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
        net->approve();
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
    check(net->updates.size() == 1 && net->updates[0].position == game.player().feet &&
          net->updates[0].mode == MtaMovement::Mode::on_foot, "missing local sync");
    auto markers = game.minimap_markers();
    check(markers.size() == 1 && markers[0].x > 2 && markers[0].x < 4, "shared interpolation");
    moved.position[1] = std::numeric_limits<double>::quiet_NaN();
    check(!session.update_players({player, player}) && !session.update_players({moved}) &&
          game.minimap_markers().size() == 1, "invalid roster mutated world");
    check(session.update_players({}) && game.minimap_markers().empty(), "stream out");
    check(session.update_players({player}), "stream in");
    game.tick(0.01);
    check(net->updates.size() == 1, "sync rate");
    game.tick(0.04);
    check(net->updates.size() == 2 && net->updates.back().velocity[2] < 0, "falling velocity");
    game.suspend();
    game.tick(1.0);
    game.resume();
    check(net->updates.size() == 2, "sent while suspended");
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

static void movement() {
    auto net = std::make_shared<Transport>();
    WorldObject distant{};
    distant.interior = 1;
    GameplayWorld world({distant}, {}, {}, {}, {{0,0,0},0,true}, 0);
    MtaGameplay game(world, net, nullptr, {});
    auto& session = game.session;
    check(session.start("local.test", 22003, "Aura", respond), "vehicle start");
    net->approve();
    session.resource_manifest({});
    check(session.spawned({5, {0,0,0}, 0, 4, 0, 0}), "vehicle spawn");
    world.spawn_vehicle(70000, {}, {}, {});
    check(world.toggle_passenger(), "enter passenger");
    game.update({}, 0.01);
    check(net->updates.size() == 1 && net->updates.back().mode == MtaMovement::Mode::passenger &&
          net->updates.back().seat == 1 && net->updates.back().vehicle == 70000 &&
          net->updates.back().position == world.passenger_position().value(), "passenger sync");
    world.toggle_passenger();
    world.set_driver_vehicle(70000);
    GameplayInput input;
    input.forward = 0.5;
    game.update(input, 0.01);
    check(net->updates.size() == 2 && net->updates.back().mode == MtaMovement::Mode::driver &&
          net->updates.back().forward == 0.5 && net->updates.back().velocity == std::array<double,3>{},
          "immediate driver transition");
    input.jump_edge = true;
    game.update(input, 0.01);
    game.update({}, 0.04);
    check(net->updates.back().jump, "lost short input");
    MtaMovement invalid;
    invalid.position[0] = std::numeric_limits<double>::quiet_NaN();
    check(!session.send_movement(invalid) && net->updates.size() == 3, "nonfinite sync");
    invalid = {};
    invalid.mode = MtaMovement::Mode::passenger;
    invalid.vehicle = 70000;
    check(!session.send_movement(invalid) && net->updates.size() == 3, "invalid passenger seat");
    net->security(MtaSecurityEvent::integrity_denied);
    game.update({}, 0.1);
    check(session.state() == MtaState::failed && net->updates.size() == 3 && !net->connected,
          "integrity revocation");
    check(session.start("local.test", 22003, "Aura", respond), "send failure start");
    net->approve();
    session.resource_manifest({});
    check(session.spawned({5, {0,0,0}, 0, 4, 0, 0}), "send failure spawn");
    game.update({}, 0.01);
    check(net->updates.size() == 4 && net->updates.back().mode == MtaMovement::Mode::on_foot &&
          net->updates.back().velocity == std::array<double,3>{}, "restart movement baseline");
    net->allow_send = false;
    game.update({}, 0.1);
    check(session.state() == MtaState::failed && !net->connected, "send failure");
}

static void scripts(Fixture& fixture) {
    Transport net;
    Downloads files;
    MtaClientSession session(&net, &files, verify);
#ifdef AURA_MTA_LUA
    auto run = [&](const std::string& script, bool client = true) {
        check(session.start("local.test", 22003, "Aura", respond), "script start");
        net.approve();
        auto entry = item("greeting");
        entry.size = static_cast<std::uint32_t>(script.size());
        entry.checksum = std::to_string(resource_crc32(script.data(), script.size()));
        entry.client_script = client;
        session.resource_manifest({entry});
        check(session.run_client_script(0).status == MtaScriptStatus::denied, "unverified script");
        files.jobs.back()(fixture.file(script));
        session.tick(1);
        auto result = session.run_client_script(0);
        check(session.run_client_script(0).status == MtaScriptStatus::denied, "script replay");
        return result;
    };
    auto result = run(R"(
        addEventHandler("onClientResourceStart", resourceRoot, function(resource)
            if source == resourceRoot then
                outputChatBox(getResourceName(resource) .. " " .. getPlayerName(localPlayer))
            end
        end)
    )");
    check(result.status == MtaScriptStatus::completed && result.chat == std::vector<std::string>{"greeting Aura"},
          "resource start event");
    check(run("outputChatBox('x')", false).status == MtaScriptStatus::denied, "data executed");
    check(run(std::string(65537, ' ')).status == MtaScriptStatus::denied, "script size limit");
    for (const auto* script : {"while true do end", "local a='a' for i=1,24 do a=a..a end",
                               "\x1bLua", "outputChatBox('bad') missing()", "for i=1,17 do outputChatBox('a') end",
                               "addEventHandler('onClientResourceStart', localPlayer, function() end)"}) {
        const auto failure = run(script);
        check(failure.status == MtaScriptStatus::failed && failure.chat.empty(), "script not contained");
    }
    check(run("if io or os or debug or require or load or package then missing() end").status ==
          MtaScriptStatus::completed, "unexpected capability");
#else
    (void)fixture;
    check(session.run_client_script(0).status == MtaScriptStatus::unavailable, "Lua disabled");
#endif
}

int main() {
    Fixture fixture;
    lifecycle(fixture);
    gameplay(fixture);
    movement();
    scripts(fixture);
}
