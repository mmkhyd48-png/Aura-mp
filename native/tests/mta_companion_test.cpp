#include "aura/gameplay_session.hpp"
#include <filesystem>
#include <fstream>
#include <random>
#include <iostream>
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
    check(world.visual_locomotion()==Locomotion::idle,"input incorrectly changed authoritative pose");
    auto changed=initial;
    changed.sequence=1;
    changed.actors[0].position[0]+=1;
    changed.actors[1].position[0]+=2;
    check(companion.accept(changed), "next snapshot");
    check(world.walker().feet==changed.actors[0].position, "authoritative movement not applied");
    check(world.visual_locomotion()==Locomotion::walk && world.remote_player_state(2)->locomotion()==Locomotion::walk,"server motion did not select walking pose");
    companion.update({},0.04);
    auto markers=world.minimap_markers(local.position,180);
    check(markers.size()==1 && markers[0].x>1603 && markers[0].x<1605, "remote interpolation");
    for (int i=0;i<30;++i) companion.update({},0.1);
    check(world.minimap_markers(local.position,180)[0].x<=1605.00001, "remote extrapolated beyond server pose");
    check(world.visual_locomotion()==Locomotion::idle && world.remote_player_state(2)->locomotion()==Locomotion::idle,"stale pose kept walking");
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
    // A valid empty collision record; initial interior needs no triangles.
        const char empty_col[72]={'C','O','L','2',64,0,0,0,'f','i','x','t','u','r','e'};
        std::ofstream(root / "map.col", std::ios::binary).write(empty_col,sizeof(empty_col));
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

static void platform_decode() {
    double rows[]{1,1600,-2500,13.55,0,7,2,1603,-2500,13.55,90,7};
    const auto decoded=decode_mta_companion_snapshot(0,1,rows,12);
    check(decoded && decoded->actors.size()==2 && decoded->actors[1].id==2,
          "platform decoder rejected valid roster");
    check(!decode_mta_companion_snapshot(-1,1,rows,12) &&
          !decode_mta_companion_snapshot(0,17,rows,12) &&
          !decode_mta_companion_snapshot(0,1,rows,11) &&
          !decode_mta_companion_snapshot(0,1,rows,102), "platform count/sequence bounds");
    rows[0]=1.5;
    check(!decode_mta_companion_snapshot(0,1,rows,12), "fractional actor identity");
    rows[0]=std::numeric_limits<double>::infinity();
    check(!decode_mta_companion_snapshot(0,1,rows,12), "infinite actor identity");
    rows[0]=1;rows[5]=8;
    check(!decode_mta_companion_snapshot(0,1,rows,12), "wrong actor model");
    rows[5]=7;rows[3]=std::numeric_limits<double>::quiet_NaN();
    check(!decode_mta_companion_snapshot(0,1,rows,12), "nonfinite actor position");
}
// Feed the actual isolated MTA server's two verified HTTP rosters through
// the same flat platform decoder and authoritative native world adapter.
static void live_roster(const char* path) {
    std::ifstream input(path);
    check(bool(input), "missing live roster fixture");
    WorldObject distant{}; distant.interior=1;
    GameplayWorld world({distant}, {}, {}, {}, {{1600,-2500,13.55},0,true}, 0);
    MtaCompanionGameplay companion(world);
    double initial_x=0;
    for (int i=0;i<2;++i) {
        std::int64_t sequence=0,local=0,count=0;
        check(bool(input>>sequence>>local>>count) && count>=6 && count<=96 && count%6==0,
              "invalid live roster header");
        std::array<double,96> rows{};
        for (int j=0;j<count;++j) check(bool(input>>rows[j]), "invalid live roster row");
        const auto snapshot=decode_mta_companion_snapshot(sequence,local,rows.data(),static_cast<std::size_t>(count));
        check(snapshot && companion.accept(*snapshot), "native adapter rejected actual MTA resource roster");
        check(world.local_player_id()==local && world.virtual_world()==65001, "actual local identity");
        companion.update({},0.05);
        if (i==0) initial_x=world.walker().feet[0];
        else check(world.walker().feet[0]>initial_x && world.minimap_markers(world.walker().feet,180).size()==1 &&
                   world.visual_locomotion()==Locomotion::walk,
                   "actual server movement, walking pose or remote roster not rendered");
    }
    std::string extra;check(!(input>>extra), "unexpected live fixture data");
    std::cout<<"PASS: real MTA resource snapshots accepted by native companion platform decoder and world adapter.\n";
}
int main(int argc,char** argv) {
    roster();host_entry();platform_decode();
    if(argc==2)live_roster(argv[1]);
    else check(argc==1,"usage: mta_companion_test [live-roster-file]");
}
