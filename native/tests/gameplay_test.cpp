#include "aura/gameplay_session.hpp"
#include "aura/mobile_input.hpp"
#include "aura/vehicle.hpp"
#include "aura/animated_character.hpp"
#include <limits>
#include <stdexcept>
#include <filesystem>
#include <fstream>

using namespace aura;
#define check(...) do { if (!(__VA_ARGS__)) throw std::runtime_error("Gameplay regression at line "+std::to_string(__LINE__)); } while(false)
static bool near(double a, double b) { return std::abs(a-b)<1e-8; }
int main() {
    MobileInput input;
    MobileInput delayed;
    delayed.retain_unconsumed_motion(true);
    delayed.movement(0,1);delayed.movement(0,0);
    check(delayed.consume().forward>0.9);
    check(delayed.consume().forward==0);
    delayed.movement(0,1);check(delayed.consume().forward>0.9);
    delayed.movement(0,.8);delayed.movement(0,0);check(delayed.consume().forward==0);
    delayed.movement(0,1);delayed.reset();check(delayed.consume().forward==0);

    input.movement(1,1);
    input.look(0.5);
    input.jump(true);
    input.jump(false);
    auto controls=input.consume();
    check(near(std::hypot(controls.strafe,controls.forward),1));
    check(near(controls.yaw_delta,0.5) && controls.jump);
    controls=input.consume();
    check(!controls.jump && near(controls.yaw_delta,0));
    input.stance(true,false);
    check(input.consume().sprint);
    input.jump(true);
    check(input.consume().jump_edge);
    check(!input.consume().jump_edge);
    input.jump(false);input.jump(true);
    check(input.consume().jump_edge);
    input.stance(true,true);
    check(input.consume().crouch);
    input.jump(false);
    input.jump(true);
    input.enter_exit();
    input.reset();
    const auto reset = input.consume();
    check(!reset.sprint && !reset.crouch && !reset.jump && !reset.jump_edge && !reset.enter_exit);
    check(near(input.consume().forward,0));
    input.configure(0.2,2);
    input.movement(0.1,0);
    check(near(input.consume().strafe,0));
    input.movement(0.6,0);
    check(near(input.consume().strafe,0.5));
    input.look(0.25);
    check(near(input.consume().yaw_delta,0.5));
    input.movement(1,1);
    controls=input.consume();
    check(near(std::hypot(controls.strafe,controls.forward),1));
    bool invalid_settings=false;
    try { input.configure(1,1); }
    catch(const std::runtime_error&) { invalid_settings=true; }
    check(invalid_settings);
    input.reset();
    input.configure(0,1);
    rw::Transform identity{{{1,0,0},{0,1,0},{0,0,1},{0,0,0}}};
    auto translated=identity;
    translated[3]={2,0,0};
    SkinBinding skin;
    skin.frames={0};
    skin.inverse_bind={identity};
    skin.vertices.push_back({{0,0,0,0},{1,0,0,0}});
    rw::Mesh mesh;
    mesh.vertices.emplace_back();
    mesh.vertices[0].position={1,2,3};
    auto palette=skin_palette(skin,{{translated,translated,-1}});
    auto posed=deform_skin(mesh,skin,palette);
    check(near(posed.vertices[0].position[0],3));
    check(near(mesh.vertices[0].position[0],1));
    const auto mixed=AnimatedCharacter::blend(mesh,posed,0.5);
    check(near(mixed.vertices[0].position[0],2));
    check(near(AnimatedCharacter::blend(mesh,posed,0).vertices[0].position[0],1));
    check(near(AnimatedCharacter::blend(mesh,posed,1).vertices[0].position[0],3));
    GroundCollision ground;
    VehicleState vehicle;
    step_vehicle(vehicle,ground,{1,0,0},0.1);
    check(near(vehicle.speed,0) && near(vehicle.position[0],0));
    WorldObject distant{};
    distant.interior=1;
    GameplayWorld world({distant},{},{},ground,{{0,0,0},0,false},0);
    check(world.resident_count()==0);
    // High water somewhere else must never pull a dry player upwards.
    const std::vector<float> lake{100,100,10,0,0, 110,100,10,0,0, 100,110,10,0,0};
    GameplayWorld dry({distant},{},{},ground,{{0,0,0},0,false},0,{}, {},lake);
    dry.update({},0.05);check(dry.walker().feet[2]<1);
    GameplayWorld wet({distant},{},{},ground,{{101,101,0},0,false},0,{}, {},lake);
    wet.update({},0.05);check(wet.walker().feet[2]>9);

    check(world.frame().batches.empty());
    world.set_interior(1); check(world.interior() == 1);
    world.set_virtual_world(42); check(world.virtual_world() == 42);
    world.apply_remote_player(77,{0,0,0},0,23,0);
    world.set_pickup({7,1240,1,{0,0,0}});
    world.set_interior(2);
    check(world.interior()==2 && world.remote_player_count()==0 && world.pickups().empty());
    world.apply_remote_player(78,{0,0,0},0,24,0);
    world.set_virtual_world(99);
    check(world.virtual_world()==99 && world.remote_player_count()==0);
    world.set_virtual_world(99);
    check(world.virtual_world()==99);
    PreviewCamera cinematic{{5,5,4},{0,0,1},{0,0,1},70,0.1,500};
    world.set_camera_override(cinematic, false); check(world.camera_override_active() && world.camera().eye[0] == 5);
    world.clear_camera_override(); check(!world.camera_override_active());
    GameplayCheckpoint checkpoint; checkpoint.active = true; checkpoint.position = {1,2,3}; checkpoint.size = {4,5,6};
    world.set_checkpoint(checkpoint); check(world.checkpoint().has_value() && world.checkpoint_at_player());
    check(world.checkpoint_transition(false)==true);
    check(!world.checkpoint_transition(false).has_value());
    checkpoint.race=true; checkpoint.position={0,0,0.5}; checkpoint.size={0.5,0.5,0.5};
    world.set_checkpoint(checkpoint);
    check(world.checkpoint_transition(true)==true);
    auto markers=world.frame();
    check(markers.batches.size()==2);
    for (const auto& batch:markers.batches) check(batch.vertices.size()==3*preview_vertex_floats);
    world.spawn_vehicle(91,VehicleState{{0,0,2}},{},{},true);
    world.set_driver_vehicle(91);
    check(world.checkpoint_transition(true)==false && world.checkpoint_at_player());
    check(world.set_network_vehicle_position(91,{10,20,3}));
    check(world.vehicle(91).position==std::array<double,3>{10,20,3});
    check(world.set_network_vehicle_angle(91,1.2));
    check(near(world.vehicle(91).yaw,1.2));
    world.remove_network_vehicle(91);
    check(world.checkpoint_transition(true)==true);
    world.clear_checkpoint(true);
    check(!world.checkpoint(true) && world.checkpoint());
    world.set_pickup({8,1240,1,{0,0,10}});
    check(!world.pickup_at_player());
    world.reset_interactions();
    check(world.pickups().empty() && world.frame().batches.empty());
    SampObjectUpdate moving;
    moving.moving=true; moving.target_position={3,4,0}; moving.move_speed=2;
    moving.target_rotation={0,0,90};
    GameplaySession::advance_object(moving,1);
    check(std::abs(moving.position[0]-1.2)<1e-5 && moving.rotation[2]==36);
    GameplaySession::advance_object(moving,2);
    check(!moving.moving && moving.position==moving.target_position && moving.rotation==moving.target_rotation);
    world.set_pickup({9, 1240, 1, {0.5, 0.5, 0}}); check(world.pickup_at_player().value() == 9);
    world.remove_pickup(9); check(!world.pickup_at_player());
    world.set_map_icon({3, 1, {2, 3, 0}, 0xffffffffu, true});
    check(world.map_icons().count(3) == 1); world.remove_map_icon(3); check(world.map_icons().empty());
    world.clear_checkpoint();
    world.set_interior(0);
    world.update({0,1,0,false},0.1);
    check(near(world.walker().feet[0],0.35));
    rw::Mesh triangle;
    triangle.vertices.resize(3);
    triangle.vertices[1].position = {0, 0.5f, 0};
    triangle.vertices[2].position = {0, 0, 0.5f};
    triangle.triangles.push_back({{0, 1, 2}, 0});
    const auto forward_ped=pedestrian_preview(triangle,{}, {0,0,0},0,world.camera());
    const auto expected_forward=character_preview(triangle,{}, {0,0,0},-1.5707963267948966,world.camera());
    check(forward_ped.batches.at(0).vertices==expected_forward.batches.at(0).vertices);
    world.set_character(triangle, {});
    world.apply_remote_player(7, {2, 0, 0}, 3.1f, 23, 30001);
    world.apply_remote_player(8, {2, 1, 0}, 1.1f, 24, 30002);
    check(world.remote_player_skin(7).value() == std::make_pair<std::uint32_t,std::uint32_t>(23, 30001));
    check(world.remote_player_skin(8).value() == std::make_pair<std::uint32_t,std::uint32_t>(24, 30002));
    world.move_remote_player(7, {4, 0, 0}, -3.1f);
    world.update({}, 0.05);
    const auto frame = world.frame();
    check(frame.batches.size() == 3);
    const auto expected_yaw = std::remainder(
        3.1f + std::remainder(-3.1f - 3.1f, 6.283185307179586) * 0.6,
        6.283185307179586);
    const auto expected_remote = pedestrian_preview(triangle, {}, {3.2, 0, 0},
                                                   expected_yaw, world.camera());
    const auto& actual_vertices = frame.batches[1].vertices;
    const auto& expected_vertices = expected_remote.batches[0].vertices;
    check(actual_vertices.size() == expected_vertices.size());
    for (std::size_t i = 0; i < actual_vertices.size(); ++i)
        check(std::abs(actual_vertices[i] - expected_vertices[i]) < 1e-6);
    // Two custom IDs retain their own geometry and never replace the default.
    auto custom_a=triangle,custom_b=triangle;
    custom_a.vertices[1].position[1]=1.5f;
    custom_b.vertices[2].position[2]=1.5f;
    check(world.set_custom_character(30001,custom_a,{}));
    check(world.set_custom_character(30002,custom_b,{}));
    const auto custom_frame=world.frame();
    check(custom_frame.batches[0].vertices==frame.batches[0].vertices);
    check(custom_frame.batches[1].vertices!=frame.batches[1].vertices);
    check(custom_frame.batches[2].vertices!=frame.batches[2].vertices);
    world.set_local_skin(7,30002);
    check(world.frame().batches[0].vertices!=frame.batches[0].vertices);
    world.set_local_skin(7,0);
    world.clear_custom_characters();
    check(world.frame().batches[1].vertices==frame.batches[1].vertices);
    world.set_remote_motion(7,{3,0,0},false);
    check(world.remote_player_state(7)->locomotion()==Locomotion::walk);
    world.set_remote_motion(7,{6,0,0},true);
    check(world.remote_player_state(7)->locomotion()==Locomotion::sprint);
    world.set_remote_motion(7,{0,0,0},false);
    check(world.remote_player_state(7)->locomotion()==Locomotion::idle);
    VehicleState car;
    car.position = {3,0,0};
    car.set_seat(1, {0.5,1,0.25});
    world.spawn_vehicle(42, car, {}, {}, true);
    world.set_remote_vehicle(7, 42, 2);
    world.remote_entering(7,42);
    auto check_rider = [&] {
        const auto& v = world.vehicle(42);
        const auto expected = pedestrian_preview(triangle, {},
            {v.position[0]+std::cos(v.yaw)-0.5*std::sin(v.yaw),
             v.position[1]+std::sin(v.yaw)+0.5*std::cos(v.yaw),0.25},v.yaw,world.camera());
        const auto scene = world.frame();
        check(scene.batches.size()==3 && !expected.batches.empty());
        check(scene.batches[1].vertices == expected.batches[0].vertices);
    };
    check_rider();
    world.move_network_vehicle(42,{5,1,0},1.0);
    world.update({},0.05);
    check(world.vehicle(42).position[0]>3 && world.vehicle(42).yaw>0);
    check_rider();
    world.set_remote_vehicle(7,42); // driver sync clears previous passenger seat
    check(world.frame().batches.size()==3);
    world.set_remote_vehicle(8,42,2);
    check(world.frame().batches.size()==3);
    world.set_remote_vehicle(7,std::nullopt);
    world.set_remote_vehicle(7,std::nullopt);
    world.set_remote_vehicle(8,42,2);
    world.clear_network_vehicles();
    world.spawn_vehicle(42,car,{},{},true);
    const auto detached=pedestrian_preview(triangle, {}, {2,1,0},1.1f,world.camera());
    check(world.frame().batches.at(2).vertices==detached.batches.at(0).vertices);
    world.remote_entering(7,42);
    check(world.frame().batches.size()==2);
    world.remove_network_vehicle(42);
    check(world.frame().batches.size()==3);
    world.remove_remote_player(7);
    world.move_remote_player(7, {5, 0, 0}, 0);
    check(world.frame().batches.size() == 2);
    GameplayController forward({{0,0,0},0,false});
    forward.update(ground,{0,1,0,false},0.1);
    check(near(forward.walker().feet[0],0.35));
    check(near(forward.walker().feet[1],0));
    GameplayController sprint({{0,0,0},0,false});
    sprint.update(ground,{0,1,0,false,true,false},0.1);
    check(near(sprint.walker().feet[0],0.6));
    GameplayController crouch({{0,0,0},0,false});
    crouch.update(ground,{0,1,0,false,true,true},0.1);
    check(near(crouch.walker().feet[0],0.15));
    check(near(crouch.camera().target[2]-crouch.walker().feet[2],0.7));
    check(!ground.trace(-16,16,10,-10));
    GameplayController diagonal({{0,0,0},0,false});
    diagonal.update(ground,{1,1,0,false},0.1);
    const auto p=diagonal.walker().feet;
    check(near(std::hypot(p[0],p[1]),0.35));
    GameplayController rotated({{0,0,0},0,false});
    rotated.update(ground,{0,1,1.5707963267948966,false},0.1);
    check(near(rotated.walker().feet[0],0));
    check(near(rotated.walker().feet[1],0.35));
    check(near(rotated.heading(),1.2));
    const auto heading=rotated.heading();
    rotated.update(ground,{0,0,0.5,false},0.1);
    check(near(rotated.heading(),heading));
    check(rotated.locomotion()==Locomotion::airborne);
    rotated.update(ground,{0,0,-0.5,false},0.1);
    const auto camera=rotated.camera();
    check(near(camera.target[1]-camera.eye[1],4));
    check(near(camera.target[2],rotated.walker().feet[2]+1.2));
    const auto before=rotated.walker().feet;
    bool rejected=false;
    try { rotated.update(ground,{0,1,std::numeric_limits<double>::quiet_NaN(),false},0.1); }
    catch (const std::runtime_error&) { rejected=true; }
    check(rejected && rotated.walker().feet==before);
    rotated.update(ground,{0,1,1,false},0);
    check(rotated.walker().feet==before);
    VehicleState visuals;
    visuals.door_damage = 1u << 2; visuals.panel_damage = 1u << 4;
    visuals.light_damage = 1u << 1; visuals.tyre_damage = 1u << 3;
    visuals.siren = 1; visuals.set_brake_lights(true);
    check(visuals.door_damaged(2) && visuals.panel_damaged(4));
    check(visuals.light_damaged(1) && visuals.tyre_damaged(3));
    check(visuals.siren_active() && visuals.brake_lights_active());
    visuals.repair();
    check(!visuals.door_damaged(2) && !visuals.panel_damaged(4) &&
          !visuals.light_damaged(1) && !visuals.tyre_damaged(3));

    // Server-authoritative death is a gameplay-session transition, not just a
    // HUD value. A positive health update must not resurrect the actor before
    // the next spawn RPC, and teardown must restore a clean session state.
    namespace fs = std::filesystem;
    const auto root = fs::temp_directory_path() / "aura-gameplay-health-fixture";
    std::error_code cleanup;
    fs::remove_all(root, cleanup);
    fs::create_directory(root);
    std::ofstream(root / "map.ide") << "objs\n1, Test, Paint, 100, 0\nend\n";
    std::ofstream(root / "map.ipl") << "inst\n1, Test, 1, 1000, 0, 0, 0, 0, 0, 1, -1\nend\n";
    std::ofstream(root / "map.img", std::ios::binary).write("VER2\0\0\0\0", 8);
    // A valid empty collision record; initial interior needs no triangles.
        const char empty_col[72]={'C','O','L','2',64,0,0,0,'f','i','x','t','u','r','e'};
        std::ofstream(root / "map.col", std::ios::binary).write(empty_col,sizeof(empty_col));
    GameplaySession session(root.string(), {0, 0, 0}, 0, true);
    // Minimal real 3D label with the oracle-encoded one-byte text "A".
    std::vector<std::uint8_t> label(27,0);
    label[0]=7;label[2]=255;label[23]=label[24]=label[25]=label[26]=255;
    label.push_back(0xe1);label.push_back(0x50);
    check(session.apply_samp_text_label({36,label,27*8+14}));
    check(session.samp_text_labels().at(7).text=="A");
    check(session.apply_samp_text_label({58,{7,0},16}) && session.samp_text_labels().empty());
    check(session.apply_samp_text_label({36,label,27*8+14}));
    session.apply_server_armour(60);
    check(session.local_armour() == 60 && !session.local_dead());
    session.apply_server_health(0);
    check(session.local_health() == 0 && session.local_dead());
    session.apply_server_health(80);
    check(session.local_health() == 0 && session.local_dead());
    session.disconnect_samp();
    check(session.samp_text_labels().empty());
    check(session.local_health() == 100 && session.local_armour() == 0 && !session.local_dead());
    fs::remove_all(root, cleanup);
}
