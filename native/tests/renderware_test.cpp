#include "aura/animation.hpp"
#include "aura/collision.hpp"
#include "aura/gameplay_world.hpp"
#include "aura/world.hpp"
#include <sstream>
#include "aura/renderware.hpp"
#include "aura/mesh_preview.hpp"

#include <cstring>
#include <limits>
#include <stdexcept>
#include <vector>

using Buffer = std::vector<std::uint8_t>;
using namespace aura::rw;

static void check(bool pass) {
    if (!pass) throw std::logic_error("Unexpected RenderWare test result");
}

static void put(Buffer& out, std::uint32_t value, unsigned count = 4) {
    for (unsigned i = 0; i < count; ++i) out.push_back(value >> (8 * i));
}

static void scalar(Buffer& out, float value) {
    std::uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    put(out, bits);
}

static Buffer chunk(std::uint32_t id, const Buffer& payload) {
    Buffer out;
    put(out, id);
    put(out, static_cast<std::uint32_t>(payload.size()));
    put(out, 0x1803ffff);
    out.insert(out.end(), payload.begin(), payload.end());
    return out;
}

static void append(Buffer& a, const Buffer& b) { a.insert(a.end(), b.begin(), b.end()); }
static Bytes view(const Buffer& data) { return {data.data(), data.size()}; }

template <class Test>
static void rejects(Test check_invalid) {
    try { check_invalid(); } catch (const std::runtime_error&) { return; }
    throw std::logic_error("Accepted malformed RenderWare fixture");
}

static Buffer dff(std::uint16_t first_index = 0, bool nonfinite = false, bool materials = false) {
    Buffer g;
    for (auto v : {12u, 1u, 3u, 1u}) put(g, v);
    for (unsigned i = 0; i < 3; ++i) append(g, {10, 20, 30, 40});
    for (auto v : {0.f, 0.f, 1.f, 0.f, 0.f, 1.f}) scalar(g, v);
    for (auto v : {1, int(first_index), 7, 2}) put(g, v, 2);
    g.resize(g.size() + 16);
    put(g, 1);
    put(g, 1);
    if (nonfinite) put(g, 0x7f800000);
    else scalar(g, 0.f);
    for (auto v : {0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f, 0.f}) scalar(g, v);
    for (unsigned i = 0; i < 3; ++i) for (auto v : {0.f, 0.f, 1.f}) scalar(g, v);
    auto list = chunk(1, {1, 0, 0, 0});
    auto geometry = chunk(1, g);
    if (materials) {
        Buffer slots;
        put(slots, 8);
        put(slots, 0xffffffff);
        for (int i = 1; i < 8; ++i) put(slots, 0);
        Buffer fields(12);
        put(fields, 1);
        auto material = chunk(1, fields);
        auto texture = chunk(1, {0,0,0,0});
        append(texture, chunk(2, {'t',0}));
        append(material, chunk(6, texture));
        auto entries = chunk(1, slots);
        append(entries, chunk(7, material));
        append(geometry, chunk(8, entries));
    }
    append(list, chunk(15, geometry));
    return chunk(16, chunk(26, list));
}

static Buffer txd(std::uint32_t format = 21, std::uint32_t length = 8,
                  std::uint32_t platform = 9) {
    Buffer t;
    put(t, platform);
    put(t, 0);
    t.resize(72);
    t[8] = 'T';
    put(t, 0x0500);
    put(t, format);
    put(t, 2, 2);
    put(t, 1, 2);
    append(t, {32, 2, 4, 1});
    put(t, length);
    append(t, {1, 2, 3, 4, 5, 6, 7, 8});
    put(t, 4);
    append(t, {9, 10, 11, 12});
    auto entries = chunk(1, {1, 0, 2, 0});
    append(entries, chunk(0x15, chunk(1, t)));
    append(entries, chunk(3, {}));
    return chunk(0x16, entries);
}

static Buffer compressed_txd(bool bc3, bool transparent = false) {
    Buffer t(72);
    t[0] = 9;
    put(t, 0);
    put(t, bc3 ? 0x35545844 : 0x31545844);
    put(t, 1, 2);
    put(t, 1, 2);
    append(t, {16, 1, 4, 9});
    put(t, bc3 ? 16 : 8);
    if (bc3) append(t, {64, 0, 0, 0, 0, 0, 0, 0});
    append(t, transparent ? Buffer{0, 0, 0, 248, 3, 0, 0, 0} :
                            Buffer{0, 248, 0, 0, 0, 0, 0, 0});
    auto entries = chunk(1, {1, 0, 2, 0});
    append(entries, chunk(0x15, chunk(1, t)));
    return chunk(0x16, entries);
}

static Buffer framed_dff(std::uint32_t parent = 1, std::uint32_t frame = 0,
                         std::uint32_t mesh_index = 0, std::uint32_t atomic_count = 2) {
    Buffer frames;
    put(frames, 2);
    for (auto v : {1.f,0.f,0.f, 0.f,1.f,0.f, 0.f,0.f,1.f, 2.f,0.f,0.f}) scalar(frames, v);
    put(frames, parent);
    put(frames, 0);
    for (auto v : {0.f,1.f,0.f, -1.f,0.f,0.f, 0.f,0.f,1.f, 10.f,20.f,0.f}) scalar(frames, v);
    put(frames, 0xffffffff);
    put(frames, 0);
    Buffer header;
    put(header, atomic_count);
    put(header, 0);
    put(header, 0);
    auto clump = chunk(1, header);
    auto frame_list = chunk(1, frames);
    Buffer plugin;
    put(plugin, 0x100); put(plugin, 5); put(plugin, 0);
    auto named_plugin=chunk(0x11e,plugin);
    append(named_plugin,chunk(39056126u,{'w','h','e','e','l','_','l','f','_','d','u','m','m','y'}));
    append(frame_list, chunk(3,named_plugin));
    append(frame_list, chunk(3, {}));
    append(clump, chunk(0x0e, frame_list));
    const auto original = dff();
    clump.insert(clump.end(), original.begin() + 12, original.end());
    for (auto ref : {frame, 1u}) {
        Buffer atomic;
        for (auto v : {ref, mesh_index, 5u, 0u}) put(atomic, v);
        append(clump, chunk(0x14, chunk(1, atomic)));
    }
    return chunk(16, clump);
}

static void world_fixture() {
    const auto mesh = dff();
    const auto textures = txd();
    Buffer img{'V','E','R','2'};
    put(img, 2);
    const auto entry = [&](unsigned sector, std::string name) {
        put(img, sector);
        put(img, 1, 2);
        put(img, 0, 2);
        img.insert(img.end(), name.begin(), name.end());
        img.resize(img.size() + 24 - name.size());
    };
    entry(1, "test.dff");
    entry(2, "paint.txd");
    img.resize(6144);
    std::copy(mesh.begin(), mesh.end(), img.begin() + 2048);
    std::copy(textures.begin(), textures.end(), img.begin() + 4096);
    std::istringstream stream(std::string(img.begin(), img.end()));
    const auto archive = aura::ImgArchive::parse(stream);
    const std::string ide = "objs\n1, Test, Paint, 100, 0\nend\n";
    const Buffer ipl = [] {
        const std::string text = "inst\n1, Test, 0, 10, 20, 30, 0, 0, 0, 1, -1\n"
            "1, Test, 1, 12, 20, 30, 0, 0, 0, 1, -1\nend\n";
        return Buffer(text.begin(), text.end());
    }();
    const auto placements = aura::read_world_objects(ide, view(ipl));
    check(placements.size() == 2 && placements[0].world[3][2] == 30);
    const auto short_draw = aura::read_world_objects("objs\n1, Test, Paint, 1, 0\nend\n", view(ipl));
    check(short_draw.size() == 2 && short_draw[0].draw_distance == 1);
    const auto parenthesized = aura::read_world_objects("objs\n1, test_(f), Paint, 100, 0\nend\n", view(ipl));
    check(parenthesized[0].model == "test_(f)");
    const auto with_plus = aura::read_world_objects("objs\n1, planter+bush, Paint, 100, 0\nend\n", view(ipl));
    check(with_plus[0].model == "planter+bush");
    rejects([&] { aura::read_world_objects("objs\n1, ../../test, Paint, 100, 0\nend\n", view(ipl)); });
    const auto animated = aura::read_world_objects("anim\n1, Test, Paint, TestAnim, 100, 0\nend\n", view(ipl));
    check(animated.size() == 2 && animated[0].model == "Test" &&
          animated[0].dictionary == "Paint" && animated[0].draw_distance == 100);
    const std::string flagged_text = "inst\n1, Test, 6145, 10, 20, 30, 0, 0, 0, 1, -1\nend\n";
    const auto flagged = aura::read_world_objects(ide, view(Buffer(flagged_text.begin(), flagged_text.end())));
    check(flagged.size() == 1 && flagged[0].interior == 1);
    const std::string negative_text = "inst\n1, Test, -1, 10, 20, 30, 0, 0, 0, 1, -1\nend\n";
    rejects([&] { aura::read_world_objects(ide, view(Buffer(negative_text.begin(), negative_text.end()))); });
    check(aura::visible_world_objects(placements, {10,20,30}, 0, 50, 3) ==
        std::vector<std::size_t>{0});
    const auto bounds=aura::read_model_visual_bounds("Test 1 2 3 40\n");
    check(bounds.size()==1&&bounds.at("test").center[1]==2&&bounds.at("test").radius==40);
    rejects([]{aura::read_model_visual_bounds("../test 1 2 3 40");});
    rejects([]{aura::read_model_visual_bounds("test 1 2 3 40\nTEST 1 2 3 40");});
    rejects([]{aura::read_model_visual_bounds("test 1 2 3 -1");});
    auto wide=placements[0];wide.world[3]={300,20,30};wide.visual_center={300,20,30};wide.visual_radius=270;
    check(aura::visible_world_objects({wide},{10,20,30},0,50,1)==std::vector<std::size_t>{0});
    wide.visual_radius=0;
    check(aura::visible_world_objects({wide},{10,20,30},0,50,1).empty());
    // Camera-aware soft stream ranking keeps close scenery but gives a
    // farther visible model priority over a slightly nearer one behind.
    auto front=placements.front(), behind=placements.front(), near_back=placements.front();
    front.lod=behind.lod=near_back.lod=-1;
    front.interior=behind.interior=near_back.interior=0;
    front.visual_radius=behind.visual_radius=near_back.visual_radius=0;
    front.draw_distance=behind.draw_distance=near_back.draw_distance=300;
    front.world[3]={80,0,0};behind.world[3]={-70,0,0};near_back.world[3]={-12,0,0};
    check(aura::visible_world_objects({behind,front},{0,0,0},0,150,1,true,{1,0})==std::vector<std::size_t>{1});
    check(aura::visible_world_objects({behind,front},{0,0,0},0,150,1,true,{-1,0})==std::vector<std::size_t>{0});
    check(aura::visible_world_objects({behind,front,near_back},{0,0,0},0,150,2,true,{1,0})==std::vector<std::size_t>({2,1}));

    auto asset = aura::read_world_asset(stream, archive, placements[0]);
    check(asset.scene.meshes.size() == 1 && asset.textures.size() == 1);
    check(asset.scene.frames[0].world[3] == std::array<double, 3>{10,20,30});
    rejects([&] { aura::read_world_objects("objs\n9999999999999999, Test, Paint, 100, 0\nend", view(ipl)); });

    Buffer collision{'C','O','L','2'};
    put(collision, 126);
    append(collision, {'t','e','s','t'});
    collision.resize(72);
    put(collision, 0, 2); put(collision, 0, 2); put(collision, 1, 2);
    collision.resize(96);
    put(collision, 104); put(collision, 122);
    collision.resize(108);
    for (auto coordinate : {0,0,0, 128,0,0, 0,128,0}) put(collision, coordinate, 2);
    for (auto index : {0,1,2}) put(collision, index, 2);
    append(collision, {9,0});
    aura::GroundCollision ground;
    check(ground.append(view(collision), placements[0]));
    const auto floor = ground.trace(10.25,20.25,40,25);
    check(floor && floor->height == 30 && floor->normal[2] == 1 && floor->material == 9);
    check(!ground.trace(12,22,40,25));
    const auto rebuilds=ground.index_rebuilds();
    check(ground.append_dynamic(7,view(collision),placements[0]));
    ground.move_dynamic(7,{10,20,30},{15,20,31},1.5707963267948966);
    check(ground.trace(14.75,20.25,40,25).has_value());
    check(!ground.trace(15.25,20.25,40,25));
    ground.remove_dynamic(7);
    check(!ground.trace(14.75,20.25,40,25));
    check(ground.index_rebuilds()==rebuilds);
    check(!ground.trace(10.25,20.25,29,25));
    // A road-level server spawn must put suspension probes above the current
    // road rather than selecting a lower overlapping collision surface.
    auto lower_layer=placements[0];lower_layer.world[3][2]=27;
    aura::GroundCollision layered;
    check(layered.append(view(collision),placements[0]));
    check(layered.append(view(collision),lower_layer));
    HandlingData handling;handling.name="TEST";handling.mass=1500;handling.turnMass=3000;
    handling.numGears=5;handling.maxVelocity=120;handling.engineAccel=10;handling.dragMult=2;
    handling.engineInertia=5;handling.tractionMult=.8f;handling.tractionLoss=.9f;
    handling.suspForce=1;handling.suspUpper=.2f;handling.suspLower=-.15f;handling.suspBias=.5f;
    handling.steeringLock=30;handling.damageMult=1;
    aura::VehicleState groundlevel;groundlevel.position={10.25,20.25,30};
    groundlevel.handling.use_open_sa(handling);
    aura::step_vehicle(groundlevel,layered,{},0);
    check(groundlevel.position[2]>30.5&&groundlevel.position[2]<31.5);

    // Collision records are indexed once; rebuilding the static window must
    // preserve server-created dynamic geometry and drop distant static faces.
    aura::CollisionLibrary library;
    library.add(view(collision));
    check(library.records() == 1 && library.find("TEST"));
    auto far = placements[0]; far.world[3][0] += 1000;
    auto near_window = library.build_window({placements[0],far},{10,20,30},0,100);
    check(near_window.trace(10.25,20.25,40,25).has_value());
    check(!near_window.trace(1010.25,20.25,40,25));
    check(near_window.append_dynamic(9,view(collision),placements[0]));
    near_window.replace_static(library.build_window({placements[0],far},{1010,20,30},0,100));
    check(near_window.trace(1010.25,20.25,40,25).has_value());
    check(near_window.trace(10.25,20.25,40,25).has_value());
    near_window.remove_dynamic(9);
    check(!near_window.trace(10.25,20.25,40,25));
    auto malformed_collision=collision;malformed_collision.pop_back();
    rejects([&] { library.add(view(malformed_collision)); });
    aura::GameplayWorld streamed({placements[0],far},{{stream,archive}},{},
        library.build_window({placements[0],far},{10,20,30},0,100),{{10.25,20.25,30},0,true},0);
    unsigned collision_reloads=0;
    streamed.set_collision_loader([&](const std::vector<aura::WorldObject>& objects,
        std::array<double,3> center,unsigned interior) {
        ++collision_reloads;return library.build_window(objects,center,interior,100);
    },{10.25,20.25,30});
    check(streamed.spawn_local_player({1010.25,20.25,33},0));
    check(collision_reloads==1 && streamed.walker().grounded);
    check(!streamed.spawn_local_player({3000,20,33},0));
    check(collision_reloads==3);
    check(streamed.spawn_local_player({1010.25,20.25,33},0));
    aura::GameplayWorld gameplay(placements, {{stream, archive}}, {}, ground,
                                 {{0, 0, 0}, 0, false}, 0);
    gameplay.spawn_vehicle(12,aura::VehicleState{{10,20,30}},{},{},true);
    gameplay.set_driver_vehicle(12);
    check(gameplay.driving());
    check(gameplay.spawn_local_player({10.25, 20.25, 33}, 1.5707963267948966));
    check(!gameplay.driving() && !gameplay.passenger());
    gameplay.remove_network_vehicle(12);
    const std::array<double, 3> spawn_feet{10.25, 20.25, 30};
    check(gameplay.walker().grounded && gameplay.walker().feet == spawn_feet);
    check(std::abs(gameplay.heading() - 1.5707963267948966) < 1e-8);
    check(!gameplay.spawn_local_player({12, 22, 33}, 0));
    check(gameplay.walker().feet == spawn_feet);
    aura::WalkerState walker{{10.15,20.15,30}, 0, true};
    aura::step_walker(walker, ground, {1,0}, false, 0.05);
    check(walker.feet[0] > 10.3 && walker.feet[2] == 30 && walker.grounded);
    aura::step_walker(walker, ground, {0,0}, true, 0.05);
    check(walker.feet[2] > 30 && !walker.grounded);
    for (unsigned n = 0; n < 20; ++n) aura::step_walker(walker, ground, {0,0}, false, 0.05);
    check(walker.feet[2] == 30 && walker.grounded && walker.vertical_speed == 0);
    collision.pop_back();
    rejects([&] { ground.append(view(collision), placements[0]); });
    auto nearby = placements;
    nearby[1].interior = 0;
    aura::WorldWindow window({{stream, archive}});
    window.update(nearby, {10,20,30}, 0, 50, 3, 1, 1000000);
    check(window.residents().size() == 2);
    check(window.residents()[0].asset == window.residents()[1].asset);
    check(window.residents()[0].asset->scene.frames[0].world[3][0] == 0);
    const auto frame = window.prepare_preview(nearby);
    check(frame.batches.size() == 1 &&
        frame.batches[0].vertices.size() == 6 * aura::preview_vertex_floats);
    // Different model dictionaries can share exactly the same texture pixels.
    auto alternate_img=img;
    const std::string alternate_name="other.dff";
    std::fill(alternate_img.begin()+16,alternate_img.begin()+40,0);
    std::copy(alternate_name.begin(),alternate_name.end(),alternate_img.begin()+16);
    std::istringstream alternate_stream(std::string(alternate_img.begin(),alternate_img.end()));
    const auto alternate_archive=aura::ImgArchive::parse(alternate_stream);
    auto mixed_objects=nearby;mixed_objects[1].model="other";
    aura::WorldWindow mixed_window({{stream,archive},{alternate_stream,alternate_archive}});
    mixed_window.update(mixed_objects,{10,20,30},0,50,3,2,1000000);
    const auto mixed_frame=mixed_window.prepare_preview(mixed_objects);
    check(mixed_frame.batches.size()==1 && mixed_frame.textures.size()==2);
    check(mixed_frame.textures[0].content_hash!=0);
    const aura::PreviewCamera camera{{10,20,36}, {10,20,30}, {0,1,0}};
    const auto camera_frame = window.prepare_preview(nearby, &camera);
    check(camera_frame.batches[0].vertices[3] == 6);
    auto invalid = camera;
    invalid.target = invalid.eye;
    rejects([&] { window.prepare_preview(nearby, &invalid); });
    const auto budget = window.decoded_bytes();
    check(budget > 0);
    window.update(nearby, {10,20,30}, 0, 50, 3, 0, budget);
    check(window.residents().size() == 2 && window.decoded_bytes() == budget &&
          window.decoded_bytes() <= budget);
    window.update(nearby, {10,20,30}, 0, 50, 3, 0, budget - 1);
    check(window.residents().empty() && window.decoded_bytes() == 0);
    window.update(nearby, {10,20,30}, 0, 50, 3, 0, budget);
    check(window.residents().empty());

    auto low = nearby[0], high = nearby[0];
    low.draw_distance = 100;
    high.draw_distance = 15;
    high.lod = 0;
    const auto assembled = aura::assemble_world_sections({low}, {{high}});
    check(aura::visible_world_objects(assembled, {10,20,30}, 0, 100, 3) ==
        std::vector<std::size_t>{1});
    check(aura::visible_world_objects(assembled, {10,20,30}, 0, 100, 1,true)==std::vector<std::size_t>{0});
    aura::WorldWindow fallback({{stream,archive}});
    fallback.update(assembled,{10,20,30},0,100,1,1,1000000);
    check(fallback.residents().size()==1&&fallback.residents()[0].object==0);
    fallback.update(assembled,{10,20,30},0,100,2,1,1000000);
    check(fallback.residents().size()==1&&fallback.residents()[0].object==1);
    check(aura::visible_world_objects(assembled, {30,20,30}, 0, 100, 3) ==
        std::vector<std::size_t>{0});
    auto far_parent=low, far_child=high;
    far_parent.world[3]={100,20,30};far_parent.draw_distance=200;
    far_child.world[3]={100,20,30};
    auto far_group=aura::assemble_world_sections({far_parent},{{far_child}});
    check(aura::visible_world_objects(far_group,{10,20,30},0,40,4).empty());
    check(aura::visible_world_objects(far_group,{10,20,30},0,40,4,true)==std::vector<std::size_t>{0});
    rejects([&] { aura::assemble_world_sections({high}, {}); });
    high.lod = 2;
    rejects([&] { aura::assemble_world_sections({low}, {{high}}); });

    const auto doc = aura::read_world_document(ide + "txdp\nPaint, Parent\nend\n", view(ipl));
    check(doc.texture_parents.at("paint") == "parent");
    auto parent_img = img;
    std::fill(parent_img.begin() + 48, parent_img.begin() + 72, 0);
    const std::string parent_name = "parent.txd";
    std::copy(parent_name.begin(), parent_name.end(), parent_img.begin() + 48);
    parent_img[4096 + 60] = 'P';
    std::istringstream parent_stream(std::string(parent_img.begin(), parent_img.end()));
    const auto parent_index = aura::ImgArchive::parse(parent_stream);
    aura::WorldWindow with_parent({{stream, archive}, {parent_stream, parent_index}}, doc.texture_parents);
    with_parent.update(doc.objects, {10,20,30}, 0, 100, 3, 1, 1000000);
    check(with_parent.residents()[0].asset->textures.size() == 2 &&
          with_parent.residents()[0].asset->textures[1].name == "P");
    aura::WorldWindow cycle({{stream, archive}}, {{"paint","paint"}});
    rejects([&] { cycle.update(doc.objects, {10,20,30}, 0, 100, 3, 1, 1000000); });
    check(cycle.residents().empty());

    Buffer binary{'b','n','r','y'};
    put(binary, 1);
    binary.resize(28);
    put(binary, 76);
    binary.resize(76);
    for (auto value : {10.f,20.f,30.f,0.f,0.f,0.f,1.f}) scalar(binary, value);
    put(binary, 1);
    put(binary, 0x101);
    put(binary, 7);
    const auto rows = aura::read_world_objects(ide, view(binary));
    check(rows.size() == 1 && rows[0].interior == 1 && rows[0].lod == 7);
    binary.pop_back();
    rejects([&] { aura::read_world_objects(ide, view(binary)); });
}

static void animation_fixture() {
    Buffer bank{'A','N','P','3'};
    bank.resize(32);
    put(bank, 1);
    const auto start = bank.size();
    bank.resize(start + 24);
    bank[start] = 'A';
    put(bank, 1);
    put(bank, 32);
    put(bank, 1);
    bank.resize(bank.size() + 24);
    put(bank, 4); put(bank, 2); put(bank, 5);
    for (int value : {0,0,0,4096,0,0,0,0, 0,0,0,-4096,60,2048,0,0}) put(bank, value, 2);
    const auto clip = aura::AnimationClip::from_ifp(bank, "a");
    check(clip.duration() == 1);
    const auto middle = clip.sample(0.5, false);
    check(middle.size() == 1 && middle[0].bone == 5 && middle[0].translation[0] == 1 &&
        middle[0].rotation[3] == 1);
    const auto rig = read_dff_scene(view(framed_dff()));
    check(rig.frames[0].bone == 5);
    const auto posed = aura::pose_frames(rig.frames, middle);
    check(posed[0].world[3] == std::array<double, 3>{10,21,0});
    check(rig.frames[0].world[3] == std::array<double, 3>{10,22,0});
    check(clip.sample(1.25, true)[0].translation[0] == 0.5);
    check(clip.sample(2, false)[0].translation[0] == 2);
    Mesh model;
    model.vertices.resize(1);
    model.vertices[0].normal={0,0,1};
    aura::SkinBinding skin;
    skin.frames={0};
    skin.inverse_bind.push_back(Transform{{{1,0,0},{0,1,0},{0,0,1},{0,0,0}}});
    skin.vertices.resize(1);
    skin.vertices[0].weights[0]=1;
    aura::AnimatedCharacter actor(model,rig.frames,skin,clip);
    using Action=aura::AnimatedCharacter::Action;
    check(!actor.has_seated_action(true)&&!actor.has_seated_action(false));
    auto alternate=bank;
    alternate[alternate.size()-5]=16; // synthetic translation of four units
    std::istringstream roles("driver=A\npassenger=missing\nenter=A\nexit=A\n");
    actor.load_actions(roles,alternate);
    check(actor.has_seated_action(true)&&!actor.has_seated_action(false));
    const auto idle=actor.sample(0.5);
    check(actor.sample_action(Action::passenger,0.5).vertices[0].position==idle.vertices[0].position);
    check(actor.sample_action(Action::driver,1.5).vertices[0].position!=idle.vertices[0].position);
    for(bool entering : {true,false}) {
        auto mid=actor.vehicle_pose(true,entering,0.125,idle);
        check(mid.vertices[0].position==actor.sample_action(Action::driver,0.5).vertices[0].position);
        check(actor.vehicle_pose(true,entering,entering?0:0.25,idle).vertices[0].position==idle.vertices[0].position);
    }
    aura::AnimatedCharacter grounded(model,rig.frames,skin,clip);
    std::istringstream seated_roles("seated=A\n");
    grounded.load_actions(seated_roles,alternate);
    check(grounded.has_seated_action(true)&&grounded.has_seated_action(false));
    grounded.ground_on_foot_root(5);
    check(grounded.sample(0).vertices[0].position==grounded.sample(0.5).vertices[0].position);
    check(grounded.sample(0).vertices[0].position[2]==0);
    rejects([&] { grounded.ground_on_foot_root(99); });
    auto scaled=skin.inverse_bind[0];
    scaled[0][0]=2; scaled[1][1]=1; scaled[2][2]=1;
    skin.inverse_bind[0]=scaled;
    model.has_normals=true;
    model.vertices[0].normal={1,1,0};
    auto deformed=aura::deform_skin(model,skin,aura::skin_palette(skin,rig.frames));
    check(std::abs(deformed.vertices[0].normal[0]) > std::abs(deformed.vertices[0].normal[1]));
    bank.pop_back();
    rejects([&] { aura::AnimationClip::from_ifp(bank, "a"); });
}

int main() {
    world_fixture();
    animation_fixture();
    auto first = chunk(3, {});
    append(first, chunk(1, {6, 7}));
    Chunks siblings(view(first));
    Chunk out;
    check(siblings.next(out) && out.type == 3 && out.payload.size == 0);
    check(siblings.next(out) && out.library_id == 0x1803ffff && out.payload.data[1] == 7);
    check(!siblings.next(out));
    rejects([&] { Chunks short_header({first.data(), 11}); short_header.next(out); });
    rejects([&] { Chunks null_buffer({nullptr, 12}); null_buffer.next(out); });
    auto overrun = chunk(1, {});
    overrun[4] = 8;
    auto parent = chunk(0x10, overrun);
    append(parent, chunk(1, {1, 2, 3, 4}));
    Chunks outer(view(parent));
    check(outer.next(out));
    rejects([&] { Chunks nested(out.payload); Chunk child; nested.next(child); });

    const auto meshes = read_dff(view(dff()));
    check(meshes.size() == 1 && meshes[0].vertices.size() == 3);
    const auto& mesh = meshes[0];
    check(mesh.has_uv && mesh.has_normals && mesh.vertices[2].position[1] == 1);
    check(mesh.vertices[0].color[3] == 40 && mesh.vertices[1].uv[0] == 1);
    check(mesh.triangles[0].indices == std::array<std::uint16_t, 3>{0, 1, 2});
    check(mesh.triangles[0].material == 7);
    const auto preview = aura::preview_vertices(mesh, 2);
    check(preview.size() == 12 && preview[0] < 0 && preview[4] > 0 && preview[6] == 1);
    rejects([&] { aura::preview_vertices(mesh, 0); });
    rejects([] { read_dff(view(dff(3))); });
    rejects([] { read_dff(view(dff(0, true))); });
    auto truncated = dff();
    truncated.pop_back();
    rejects([&] { read_dff(view(truncated)); });

    const auto scene = read_dff_scene(view(framed_dff()));
    check(scene.frames[0].name=="wheel_lf_dummy");
    check(scene.frames.size() == 2 && scene.meshes.size() == 1 && scene.atomics.size() == 2);
    check(scene.atomics[0].mesh == scene.atomics[1].mesh && scene.atomics[0].flags == 5);
    const auto origin = std::array<double, 3>{0, 0, 0};
    check(transform_point(scene.frames[scene.atomics[0].frame].world, origin) ==
        std::array<double, 3>{10, 22, 0});
    check(transform_point(scene.frames[scene.atomics[1].frame].world, origin) ==
        std::array<double, 3>{10, 20, 0});
    check(transform_point(scene.frames[0].world, {1, 0, 0}) ==
        std::array<double, 3>{10, 23, 0});
    rejects([] { read_dff_scene(view(framed_dff(0))); });
    rejects([] { read_dff_scene(view(framed_dff(2))); });
    rejects([] { read_dff_scene(view(framed_dff(1, 2))); });
    rejects([] { read_dff_scene(view(framed_dff(1, 0, 1))); });
    rejects([] { read_dff_scene(view(framed_dff(1, 0, 0, 1))); });
    rejects([] { read_dff_scene(view(framed_dff(1, 0, 0, 3))); });

    auto materialScene = read_dff_scene(view(dff(0, false, true)));
    check(materialScene.meshes[0].materials.size() == 8);
    check(materialScene.meshes[0].materials[7].texture == "t");
    auto dictionary = read_txd(view(txd()));
    rejects([&] { aura::make_preview_scene(materialScene, {}); });
    materialScene.meshes.push_back(materialScene.meshes[0]);
    materialScene.meshes[1].materials[7].texture = "second";
    auto translated = materialScene.frames[0];
    translated.world[3][0] = 3;
    translated.world[3][2] = 0.5;
    materialScene.frames.push_back(translated);
    materialScene.atomics.push_back({1, 1, 0});
    auto second = dictionary.front();
    second.name = "second";
    dictionary.push_back(second);
    const auto prepared = aura::make_preview_scene(materialScene, dictionary);
    check(prepared.batches.size() == 2 && prepared.batches[0].texture == 0 &&
        prepared.batches[1].texture == 1);
    check(prepared.batches[0].vertices[0] < 0 && prepared.batches[1].vertices[0] > 0);
    const auto& near = prepared.batches[1].vertices;
    const auto& far = prepared.batches[0].vertices;
    check(near.size() == 3 * aura::preview_vertex_floats && near[3] < far[3]);
    check(near[2] / near[3] < far[2] / far[3] && near[6] > 0.99f);
    const aura::PreviewCamera light_cam_a{{0,-5,2},{0,0,0}};
    const aura::PreviewCamera light_cam_b{{5,0,2},{0,0,0}};
    auto lit_a=aura::make_preview_scene(materialScene,dictionary,&light_cam_a);
    auto lit_b=aura::make_preview_scene(materialScene,dictionary,&light_cam_b);
    check(lit_a.batches.at(0).vertices.at(6)==lit_b.batches.at(0).vertices.at(6));
    const auto fitted = aura::fit_preview_batch(prepared.batches[1], 2);
    check(fitted[0] == near[0] / 2 && fitted[3] == near[3]);

    const auto textures = read_txd(view(txd()));
    check(textures.size() == 1 && textures[0].name == "T" && textures[0].width == 2);
    check(aura::valid_preview_texture(textures[0]));
    auto invalid_lighting = aura::PreviewLighting{};
    invalid_lighting.fog_density = -1;
    rejects([&] { aura::make_preview_scene(read_dff_scene(view(framed_dff())), textures, nullptr, invalid_lighting); });
    check(!aura::valid_preview_texture(Texture{}));
    check(textures[0].rgba == Buffer({3, 2, 1, 4, 7, 6, 5, 8}));
    check(read_txd(view(txd(22)))[0].rgba[3] == 255);
    rejects([] { read_txd(view(txd(21, 7))); });
    rejects([] { read_txd(view(txd(21, 8, 8))); });
    check(read_txd(view(compressed_txd(false)))[0].rgba == Buffer({255, 0, 0, 255}));
    check(read_txd(view(compressed_txd(false, true)))[0].rgba == Buffer({0, 0, 0, 0}));
    check(read_txd(view(compressed_txd(true)))[0].rgba == Buffer({255, 0, 0, 64}));
    rejects([] { read_txd(view(txd(0x31545844))); });
    std::vector<sa::WaterPoly> water(1);
    water[0].n = 4;
    water[0].x[1] = 4; water[0].y[2] = 4; water[0].x[2] = 4; water[0].x[3] = 0; water[0].y[3] = 4;
    water[0].z[0] = water[0].z[1] = water[0].z[2] = water[0].z[3] = 2;
    water[0].flowX[0] = 1; water[0].flowY[0] = -1;
    const auto waterMesh = aura::build_water_surface(water);
    check(waterMesh.size() == 30 && waterMesh[2] == 2 && waterMesh[15] == 0);
    const aura::PreviewCamera wc{{0,-5,4},{0,0,2},{0,0,1},60,0.1,100};
    auto waterPreview=aura::project_water_surface(waterMesh,wc);
    check(waterPreview.size()==6*aura::preview_vertex_floats && waterPreview[3]>0);
    auto moved=wc; moved.eye[0]+=2; moved.target[0]+=2;
    auto displaced=aura::project_water_surface(waterMesh,moved);
    check(std::abs(waterPreview[0]-displaced[0])>0.1);
    rejects([&]{aura::project_water_surface({1,2,3},wc);});
    // Row-strip ordering from original processed water.dat must cover both halves.
    water[0].x[2]=0;water[0].x[3]=4;
    const auto strip=aura::build_water_surface(water);
    check(strip.size()==30 && strip[15]==4 && strip[20]==4 && strip[21]==4);
    water[0].flowX[0] = std::numeric_limits<float>::quiet_NaN();
    check(aura::build_water_surface(water).empty());
}
