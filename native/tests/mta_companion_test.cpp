#include "aura/gameplay_session.hpp"
#include <filesystem>
#include <fstream>
#include <random>
#include <cmath>
#include <limits>
#include <stdexcept>

using namespace aura;
void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
static void roster() {
    WorldObject distant{};
    distant.interior = 1;
    GameplayWorld world({distant}, {}, {}, {}, {{1600,-2500,13.55},0,true}, 0);
    MtaCompanionGameplay companion(world);
    const MtaCompanionActor local{1,{1600,-2500,13.55},0,7};
    const MtaCompanionActor remote{2,{1603,-2500,13.55},90,7};
    auto initial = MtaCompanionSnapshot{0,1,65001,{local,remote}};
    check(!companion.accept({1,1,65001,{local}}), "requires sequence zero");
    check(!companion.accept({0,1,0,{local}}), "wrong reserved dimension");
    check(!companion.accept({0,1,65001,{remote}}), "missing local actor");
    check(companion.accept(initial), "initial companion snapshot");
    check(world.virtual_world()==65001 && world.local_player_id()==1 &&
          world.local_skin().first==7 && !world.controllable(), "wrong authoritative metadata");
    check(world.walker().feet==local.position && world.minimap_markers(local.position,180).size()==1,
          "initial pose or roster");
    GameplayInput input{};
    input.strafe=1; input.forward=1; input.jump=true; input.enter_exit=true;
    companion.update(input, 0.1);
    const auto direction=companion.direction();
    check(std::abs(std::hypot(direction[0], direction[1])-1)<1e-12, "normalized direction");
    check(world.walker().feet==local.position && !world.driving(), "client moved authoritative actor");
    auto changed=initial;
    changed.sequence=1;
    changed.actors[0].position[0]+=1;
    changed.actors[1].position[0]+=2;
    check(companion.accept(changed), "next snapshot");
    check(world.walker().feet==changed.actors[0].position, "authoritative movement not applied");
    companion.update({},0.04);
    auto markers=world.minimap_markers(local.position,180);
    check(markers.size()==1 && markers[0].x>1603 && markers[0].x<1605, "remote interpolation");
    for (int i=0;i<30;++i) companion.update({},0.1);
    check(world.minimap_markers(local.position,180)[0].x<=1605.00001, "remote extrapolated beyond server pose");
    auto bad=changed;
    bad.sequence=2;
    bad.actors[0].position[0]=std::numeric_limits<double>::quiet_NaN();
    check(!companion.accept(bad), "accepted NaN");
    bad=changed; bad.sequence=2; bad.actors.push_back(local);
    check(!companion.accept(bad), "accepted duplicate actor");
    bad=changed; bad.sequence=2; bad.actors[0].position[0]=1700;
    check(!companion.accept(bad), "accepted out-of-arena actor");
    check(!companion.accept(initial) && world.walker().feet==changed.actors[0].position,
          "replay or rejected roster mutated local actor");
    changed.sequence=2; changed.actors.resize(1);
    check(companion.accept(changed) && world.minimap_markers(local.position,180).empty(), "missing roster cleanup");
    companion.clear();
    check(!companion.active() && world.local_player_id()==0 && world.virtual_world()==0 &&
          world.controllable() && companion.direction()==std::array<double,2>{}, "session teardown");
    check(companion.accept(initial), "reconnect");
}

static void host_entry() {
    namespace fs = std::filesystem;
    const auto root=fs::temp_directory_path()/("aura-companion-"+std::to_string(std::random_device{}()));
    check(fs::create_directory(root), "create fixture");
    struct Cleanup { fs::path path; ~Cleanup(){std::error_code code;fs::remove_all(path,code);} } cleanup{root};
    std::ofstream(root/"map.ide") << "objs\n1, Test, Paint, 100, 0\nend\n";
    std::ofstream(root/"map.ipl") << "inst\n1, Test, 1, 1000, 0, 0, 0, 0, 0, 1, -1\nend\n";
    std::ofstream(root/"map.img",std::ios::binary).write("VER2\0\0\0\0",8);
    std::ofstream(root/"map.col").put('\n');
    GameplaySession host(root.string(),{1600,-2500,13.55},0,true);
    check(host.start_mta_companion() && !host.start_mta_companion(), "host start gate");
    check(!host.connect_samp({"127.0.0.1",7777},"Aura",0), "SA-MP accepted simultaneously");
    check(!host.start_mta(nullptr,nullptr,{},"127.0.0.1",22003,"Aura",{}),
          "native MTA accepted simultaneously");
    check(host.apply_mta_companion({0,1,65001,{{1,{1600,-2500,13.55},0,7},
        {2,{1603,-2500,13.55},90,7}}}), "host apply");
    host.input().movement(0.5,0);
    host.tick(0.1);
    check(host.virtual_world()==65001 && host.minimap_markers().size()==1 &&
          host.player().feet==std::array<double,3>{1600,-2500,13.55} &&
          host.mta_companion_direction()[0]>0, "host render state/direction");
    host.suspend();
    check(host.mta_companion_direction()==std::array<double,2>{}, "suspended direction");
    host.resume();
    host.stop_mta_companion();
    check(host.minimap_markers().empty() && host.virtual_world()==0 &&
          !host.apply_mta_companion({}), "host cleanup");
}

int main() { roster(); host_entry(); }
