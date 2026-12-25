#pragma once
#include "aura/gameplay_world.hpp"
#include <fstream>
#include <cctype>
#include <filesystem>
#include <set>
#include "aura/skin_decode.hpp"
#include "aura/environment.hpp"
#include "aura/asset_discovery.hpp"
#include "aura/carcols.hpp"
#include "TextData.h"

namespace aura {
// Owns archive streams and the world built from explicit or discovered assets.
class GameplayFiles {
public:
    const EnvironmentData& environment() const noexcept { return environment_; }
    GameplayFiles(const GameAssetPaths& assets, std::array<double,3> spawn,
                  unsigned interior, GameplayWorldLimits limits = {}, bool require_ground = true)
        : GameplayFiles(assets.ide, assets.ipl, assets.imgs, assets.cols, spawn, interior,
                        limits, assets.timecyc, assets.water, assets.handling, require_ground, assets.visual_bounds) {
        if (!assets.vehicle_definitions.empty())
            vehicle_definitions_.LoadFile(assets.vehicle_definitions);
        if (!assets.carcols.empty()) {
            std::ifstream input(assets.carcols);
            if (input) carcols_.load(input);
        }
    }

    GameplayFiles(const std::string& ide, const std::string& ipl,
                  const std::string& img, const std::vector<std::string>& cols,
                  std::array<double,3> spawn, unsigned interior,
                  GameplayWorldLimits limits = {},
                  const std::string& timecyc = {}, const std::string& water = {},
                  const std::string& handling = {})
        : GameplayFiles(ide, ipl, std::vector<std::string>{img}, cols, spawn, interior,
                        limits, timecyc, water, handling) {}

    GameplayFiles(const std::string& ide, const std::string& ipl,
                  const std::vector<std::string>& imgs, const std::vector<std::string>& cols,
                  std::array<double,3> spawn, unsigned interior,
                  GameplayWorldLimits limits = {},
                  const std::string& timecyc = {}, const std::string& water = {},
                  const std::string& handling = {}, bool require_ground = true, const std::string& visual_bounds = {})
        : streams_(), indexes_() {
        if (imgs.empty() || imgs.size() > 16) throw std::runtime_error("Invalid IMG archive list");
        std::vector<WorldArchiveSource> archives;
        for (const auto& path : imgs) {
            auto stream = std::make_unique<std::ifstream>(path, std::ios::binary);
            if (!*stream) throw std::runtime_error("Cannot open IMG archive");
            auto index = std::make_unique<ImgArchive>(ImgArchive::parse(*stream));
            archives.push_back({*stream, *index});
            streams_.push_back(std::move(stream));
            indexes_.push_back(std::move(index));
        }
        if (cols.empty() || cols.size()>32 || interior>255 ||
            !std::all_of(spawn.begin(),spawn.end(),[](double v){return std::isfinite(v);}))
            throw std::runtime_error("Invalid gameplay spawn or collision inputs");
        for (const auto& path : cols) {
            const auto bytes=read(path,32*1024*1024);
            collision_library_.add({bytes.data(),bytes.size()});
        }
        if (!handling.empty() && !handling_cfg_.load(handling))
            throw std::runtime_error("Malformed handling.cfg");
        const auto definitions=read(ide,16*1024*1024);
        const auto placements=read(ipl,16*1024*1024);
        auto doc=read_world_document(
            std::string_view(reinterpret_cast<const char*>(definitions.data()),definitions.size()),
            {placements.data(),placements.size()});
        if (placements.size()>=4 && std::string_view(
            reinterpret_cast<const char*>(placements.data()),4)=="bnry") {
            for(auto& object:doc.objects) object.lod=-1;
        } else {
            doc.objects=assemble_world_sections(std::move(doc.objects),{});
        }
        std::map<std::string,ModelVisualBounds> measured;
        if(!visual_bounds.empty()) {
            const auto bytes=read(visual_bounds,2*1024*1024);
            measured=read_model_visual_bounds({reinterpret_cast<const char*>(bytes.data()),bytes.size()});
        }
        for(auto& object:doc.objects) {
            auto key=object.model;
            for(auto& c:key)if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');
            if(const auto found=measured.find(key);found!=measured.end()) {
                object.visual_center=rw::transform_point(object.world,found->second.center);
                object.visual_radius=found->second.radius;
            } else if(const auto* bounds=collision_library_.find_for(object)) {
                object.visual_center=rw::transform_point(object.world,bounds->center);
                object.visual_radius=bounds->radius;
            }
        }
        // Load bounded static collision independently of visual LOD. The
        // window is rebuilt after the local actor moves or teleports.
        auto ground=collision_library_.build_window(doc.objects,spawn,interior,400);
        const auto hit=ground.trace(spawn[0],spawn[1],spawn[2]+2,spawn[2]-10);
        const bool grounded = hit && hit->normal[2] >= 0.65;
        if (require_ground && !grounded)
            throw std::runtime_error("No walkable collision near gameplay spawn");
        if (grounded) spawn[2] = hit->height;
        PreviewLighting lighting{};
        if (!timecyc.empty() || !water.empty()) {
            if (timecyc.empty() || water.empty() || !environment_.load(timecyc, water))
                throw std::runtime_error("Invalid environment data");
            lighting = environment_.lighting();
        }
        world_=std::make_unique<GameplayWorld>(std::move(doc.objects),
            std::move(archives),
            std::move(doc.texture_parents),std::move(ground),
            WalkerState{spawn,0,grounded},interior,limits,lighting,
            build_water_surface(environment_.water_polygons()));
        world_->set_collision_loader([this](const std::vector<WorldObject>& objects,
                                     std::array<double,3> center,unsigned area) {
            return collision_library_.build_window(objects,center,area,400);
        },spawn);
    }
    GameplayFiles(const GameplayFiles&)=delete;
    GameplayFiles& operator=(const GameplayFiles&)=delete;
    GameplayFiles(GameplayFiles&&)=delete;
    GameplayFiles& operator=(GameplayFiles&&)=delete;
    // Static single-atomic character preview; skeletal skin decoding is separate.
    void load_character(const std::string& dff,const std::string& txd) {
        const auto geometry=read(dff,16*1024*1024);
        const auto dictionary=read(txd,32*1024*1024);
        install_character(rw::read_dff_scene({geometry.data(), geometry.size()}),
                          rw::read_txd({dictionary.data(), dictionary.size()}));
    }
    bool load_custom_character(std::uint32_t id,const std::string& dff,const std::string& txd) {
        const auto geometry=read(dff,16*1024*1024);
        const auto dictionary=read(txd,32*1024*1024);
        return world_->set_custom_character(id,static_character_mesh(rw::read_dff_scene({geometry.data(),geometry.size()})),
            rw::read_txd({dictionary.data(),dictionary.size()}));
    }
    void set_environment_state(std::uint8_t time, std::uint8_t weather) {
        environment_.set_time(static_cast<float>(time), weather);
        if (world_) { world_->set_environment_state(time, weather); world_->set_lighting(environment_.lighting()); }
    }

    // A private import may optionally provide a prepared, original animated
    // character. Restrict discovery to fixed names under the selected game
    // directory; malformed or absent optional packs fall back to IMG visuals.
    bool load_default_animated_character(const std::string& directory) {
        try {
            namespace fs=std::filesystem;
            const auto root=fs::canonical(directory);
            const auto folder=root/"character";
            const auto safe=[&](const char* name)->std::string {
                const auto path=fs::canonical(folder/name);
                const auto relative=path.lexically_relative(root);
                if(relative.empty()||*relative.begin()==".."||!fs::is_regular_file(path))
                    throw std::runtime_error("Invalid optional character asset path");
                return path.string();
            };
            const auto dff=safe("male01.dff"),txd=safe("male01.txd"),ifp=safe("locomotion.ifp");
            const auto mapping=safe("locomotion.ifp.locomotion");
            if(mapping!=ifp+".locomotion")
                throw std::runtime_error("Animation mapping is not adjacent to bank");
            load_animated_dff(dff,txd,ifp,{});
            return true;
        } catch(const std::exception&) { return false; }
    }

    void load_default_character() {
        // Optional stock pedestrian from the player's own IMG. A map-only
        // installation can still run without a character mesh.
        const WorldObject pedestrian{7, 0, -1, "male01", "male01", 0,
            {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0, 0, 0}}}};
        for (std::size_t i = 0; i < indexes_.size(); ++i) {
            if (!indexes_[i]->find("male01.dff") || !indexes_[i]->find("male01.txd")) continue;
            try {
                auto asset = read_world_asset(*streams_[i], *indexes_[i], pedestrian);
                install_character(std::move(asset.scene), std::move(asset.textures));
                return;
            } catch (const std::runtime_error&) {
                // An unsupported optional model must not prevent opening the map.
                streams_[i]->clear();
            }
        }
    }

    void load_animated_dff(const std::string& dff,const std::string& txd,
        const std::string& ifp,const std::map<Locomotion,std::string>& names) {
        auto asset=read_animated_asset(dff,txd,ifp,names);
        world_->set_animated_character(std::move(asset.first),std::move(asset.second));
    }
    // Optional numeric stock-skin files are private imports, not downloaded assets.
    bool load_stock_animated_character(const std::string& directory,std::uint32_t id) {
        if (id==7 || id>311 || directory.empty()) return false;
        if (world_->has_stock_character(id)) return true;
        if (world_->stock_character_count()>=24) return false;
        try {
            namespace fs=std::filesystem;
            const auto root=fs::canonical(directory);
            const auto folder=root/"character";
            const auto safe=[&](const fs::path& name,std::uintmax_t cap)->std::string {
                const auto path=fs::canonical(folder/name);
                const auto relative=path.lexically_relative(root);
                if(relative.empty()||*relative.begin()==".."||!fs::is_regular_file(path)||fs::file_size(path)>cap)
                    throw std::runtime_error("Invalid stock character asset path");
                return path.string();
            };
            const auto stem=fs::path("stock")/std::to_string(id);
            const auto bank=safe("locomotion.ifp",32*1024*1024);
            if (safe("locomotion.ifp.locomotion",4096)!=bank+".locomotion") return false;
            if (fs::exists(folder/"locomotion.ifp.actions") &&
                safe("locomotion.ifp.actions",4096)!=bank+".actions") return false;
            auto asset=read_animated_asset(safe(stem.string()+".dff",4*1024*1024),
                safe(stem.string()+".txd",4*1024*1024),bank,{});
            return world_->set_stock_animated_character(id,std::move(asset.first),std::move(asset.second));
        } catch(const std::exception&) { return false; }
    }
    using AnimatedAsset=std::pair<AnimatedCharacter,std::vector<rw::Texture>>;
    static AnimatedAsset read_animated_asset(const std::string& dff,const std::string& txd,
        const std::string& ifp,const std::map<Locomotion,std::string>& names) {
        const auto data=read(dff,16*1024*1024);
        const rw::Bytes bytes{data.data(),data.size()};
        auto scene=rw::read_dff_scene(bytes);
        if(scene.atomics.size()!=1)throw std::runtime_error("Expected single skinned atomic");
        auto mesh=std::move(scene.meshes.at(scene.atomics.front().mesh));
        auto skin=decode_skin_payload(rw::find_dff_skin(bytes,scene.atomics.front().mesh),
            mesh.vertices.size(),std::move(scene.skin_frames));
        return make_animated_asset(std::move(mesh),std::move(scene.frames),std::move(skin),txd,ifp,names);
    }
    // Explicit bind-data entry point, also used by the DFF skin decoder.
    void load_animated_character(rw::Mesh mesh,std::vector<rw::Frame> frames,
        SkinBinding skin,const std::string& txd,const std::string& ifp,
        const std::map<Locomotion,std::string>& names) {
        auto asset=make_animated_asset(std::move(mesh),std::move(frames),std::move(skin),txd,ifp,names);
        world_->set_animated_character(std::move(asset.first),std::move(asset.second));
    }
    static AnimatedAsset make_animated_asset(rw::Mesh mesh,std::vector<rw::Frame> frames,
        SkinBinding skin,const std::string& txd,const std::string& ifp,
        const std::map<Locomotion,std::string>& names) {
        auto selected=names;
        int rooted_bone=-1;
        std::ifstream mapping(ifp+".locomotion");
        if(mapping) {
            selected.clear();
            const std::map<std::string,Locomotion> roles{{"idle",Locomotion::idle},{"walk",Locomotion::walk},
                {"sprint",Locomotion::sprint},{"crouch_idle",Locomotion::crouch_idle},
                {"crouch_walk",Locomotion::crouch_walk},{"airborne",Locomotion::airborne}};
            char row[160]; unsigned lines=0;
            while(lines++<8 && mapping.getline(row,sizeof(row))) {
                std::string line(row);
                if(!line.empty()&&line.back()=='\r')line.pop_back();
                auto eq=line.find('=');
                if(eq==line.npos)throw std::runtime_error("Invalid locomotion mapping");
                auto key=line.substr(0,eq),value=line.substr(eq+1);
                if(key=="root") {
                    if(rooted_bone>=0||value.empty()||value.size()>5||value.find_first_not_of("0123456789")!=value.npos)
                        throw std::runtime_error("Invalid animation root bone");
                    rooted_bone=std::stoi(value);
                    if(rooted_bone>65535)throw std::runtime_error("Animation root exceeds limit");
                } else {
                    auto role=roles.find(key);
                    if(role==roles.end()||!selected.emplace(role->second,value).second)
                        throw std::runtime_error("Invalid locomotion role");
                }
            }
            if(!mapping.eof())throw std::runtime_error("Locomotion mapping exceeds limit");
        }
        const auto idle=selected.find(Locomotion::idle);
        if(idle==selected.end()||idle->second.empty()||selected.size()>6)
            throw std::runtime_error("An idle animation and at most six clips are required");
        const auto bytes=read(ifp,32*1024*1024);
        const auto dictionary=read(txd,32*1024*1024);
        AnimatedCharacter character(std::move(mesh),std::move(frames),std::move(skin),
            AnimationClip::from_ifp(bytes,idle->second));
        for(const auto& entry:selected) {
            if(entry.second.empty()||entry.second.size()>128)
                throw std::runtime_error("Invalid animation name");
            if(entry.first!=Locomotion::idle)
                character.set_clip(entry.first,AnimationClip::from_ifp(bytes,entry.second));
        }
        if(rooted_bone>=0)character.ground_on_foot_root(rooted_bone);
        std::ifstream actions(ifp + ".actions");
        if (actions) character.load_actions(actions, bytes);
        // Optional separate original banks supplied alongside the private
        // locomotion bank. Never follow an auxiliary symlink or fail the
        // primary character load just because an optional bank is absent.
        namespace fs=std::filesystem;
        const auto folder=fs::path(ifp).parent_path();
        const auto optional_file=[](const fs::path& path,std::uintmax_t cap) {
            std::error_code ec;
            return fs::is_regular_file(path,ec)&&!fs::is_symlink(path,ec)&&!ec&&fs::file_size(path,ec)<=cap&&!ec;
        };
        try {
            const auto bank=folder/"vehicle.ifp",meta=folder/"vehicle.ifp.actions";
            if(optional_file(bank,16*1024*1024)&&optional_file(meta,4096)) {
                std::ifstream mappings(meta);
                character.load_actions(mappings,read(bank.string(),16*1024*1024));
            }
        } catch(const std::exception&) {}
        try {
            const auto bank=folder/"swimming.ifp",meta=folder/"swimming.ifp.clip";
            if(optional_file(bank,16*1024*1024)&&optional_file(meta,128)){
                std::ifstream mapping(meta);std::string name;
                if(std::getline(mapping,name)&&!name.empty()&&name.size()<=24&&
                   name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_ -")==name.npos)
                    character.set_clip(Locomotion::swimming,AnimationClip::from_ifp(read(bank.string(),16*1024*1024),name));
            }
        } catch(const std::exception&) {}
        return {std::move(character),rw::read_txd({dictionary.data(),dictionary.size()})};
    }
    void load_vehicle(VehiclePool::Id id,const std::string& dff,const std::string& txd) {
        const auto geometry=read(dff,16*1024*1024);
        const auto dictionary=read(txd,32*1024*1024);
        const auto scene=rw::read_dff_scene({geometry.data(),geometry.size()});
        auto textures=rw::read_txd({dictionary.data(),dictionary.size()});
        auto state = world_->nearby_vehicle_spawn();
        apply_vehicle_handling(state, std::filesystem::path(dff).stem().string());
        apply_original_wheels(state,scene,nullptr);
        apply_original_seats(state,scene);
        auto mesh = merge_vehicle(scene, textures);
        world_->spawn_vehicle(id, state, std::move(mesh), std::move(textures));
    }
    // Authorized 0.3DL/resource-manager entry point. Wire registration stays
    // in the protocol backend; this method performs bounded validation and
    // atomically replaces the runtime vehicle model through existing loaders.
    bool load_custom_vehicle(VehiclePool::Id id, const std::string& dff, const std::string& txd) {
        try {
            if (!id || std::filesystem::path(dff).extension() != ".dff" ||
                std::filesystem::path(txd).extension() != ".txd") return false;
            load_vehicle(id, dff, txd);
            return true;
        } catch (const std::runtime_error&) { return false; }
    }
    bool load_custom_object_model(std::int32_t model, const std::string& dff, const std::string& txd) {
        try {
            if (model <= 0 || model > 20000 || std::filesystem::path(dff).extension() != ".dff" || std::filesystem::path(txd).extension() != ".txd") return false;
            auto geometry=read(dff,16*1024*1024); auto dictionary=read(txd,32*1024*1024);
            auto scene=rw::read_dff_scene({geometry.data(),geometry.size()}); auto textures=rw::read_txd({dictionary.data(),dictionary.size()});
            if (scene.atomics.empty()) return false;
            auto mesh=scene.meshes.at(scene.atomics.front().mesh);
            world_->set_network_object_model(model,std::move(mesh),std::move(textures)); return true;
        } catch (const std::runtime_error&) { return false; }
    }
    // A locally imported car can be spawned without a server. Unlike network
    // streaming, never create a placeholder when the original model is absent.
    bool spawn_local_original_vehicle(VehiclePool::Id id, int model) {
        try {
            if (world_->has_vehicle(id)) return false;
            auto state=world_->nearby_vehicle_spawn();
            if (const auto* def=vehicle_definitions_.FindVehicle(model)) {
                auto colours=carcols_.vehicle_combinations(def->model);
                if (colours.empty()) colours=carcols_.vehicle_combinations(static_cast<unsigned>(model));
                if (!colours.empty()) { state.colour1=colours.front()[0];state.colour2=colours.front()[1]; }
            }
            return stream_vehicle(id, model, state, false);
        } catch (const std::runtime_error&) { return false; }
    }
    bool stream_vehicle(VehiclePool::Id id, int model, VehicleState state, bool network=true) {
        const auto replace = world_->has_vehicle(id);
        if (replace&&!network) return false;
        if (const auto* def = vehicle_definitions_.FindVehicle(model)) {
            apply_vehicle_handling(state, def->handling);
            for (std::size_t i = 0; i < indexes_.size(); ++i) {
                if (!indexes_[i]->find(def->model + ".dff") || !indexes_[i]->find(def->txd + ".txd")) continue;
                try {
                    const WorldObject object{model, 0, -1, def->model, def->txd, 0,
                        {{{1,0,0},{0,1,0},{0,0,1},{0,0,0}}}};
                    auto asset = read_world_asset(*streams_[i], *indexes_[i], object);
                    apply_original_wheels(state,asset.scene,def);
                    apply_original_seats(state,asset.scene);
                    auto mesh = merge_vehicle(asset.scene, asset.textures);
                    apply_carcols(mesh, state.colour1, state.colour2);
                    if (replace) world_->replace_network_vehicle(id, state, std::move(mesh), std::move(asset.textures));
                    else world_->spawn_vehicle(id, state, std::move(mesh), std::move(asset.textures), network);
                    return true;
                } catch (const std::runtime_error&) {
                    streams_[i]->clear();
                }
            }
        }
        if (network) {
            if (replace) world_->replace_network_vehicle(id, state, {}, {});
            else world_->spawn_vehicle(id, state, {}, {}, true);
        }
        return false;
    }
    GameplayWorld& world() {return *world_;}
    const GameplayWorld& world() const {return *world_;}
    const Carcols& carcols() const noexcept { return carcols_; }
    bool load_carcols(const std::string& path) {
        if (path.empty()) return false;
        std::ifstream input(path);
        return input && carcols_.load(input);
    }
    std::optional<std::pair<std::string,std::string>> standard_object_model(int id) const {
        if (const auto* object = vehicle_definitions_.Find(id)) return std::pair<std::string,std::string>{object->model, object->txd};
        return {};
    }
    bool load_standard_object_model(int id) {
        const auto names = standard_object_model(id); if (!names) return false;
        for (std::size_t i=0;i<indexes_.size();++i) {
            const auto dff = indexes_[i]->find(names->first + ".dff"); const auto txd = indexes_[i]->find(names->second + ".txd");
            if (!dff || !txd) continue;
            try {
                auto read_entry = [&](const ImgEntry* entry) { std::vector<std::uint8_t> data(static_cast<std::size_t>(entry->stored_bytes)); streams_[i]->seekg(static_cast<std::streamoff>(entry->offset)); if (!streams_[i]->read(reinterpret_cast<char*>(data.data()), data.size())) throw std::runtime_error("Truncated IMG model"); return data; };
                auto geometry=read_entry(dff), dictionary=read_entry(txd); auto scene=rw::read_dff_scene({geometry.data(),geometry.size()});
                if (scene.atomics.empty()) continue; world_->set_network_object_model(id, scene.meshes.at(scene.atomics.front().mesh), rw::read_txd({dictionary.data(),dictionary.size()})); return true;
            } catch (const std::runtime_error&) { streams_[i]->clear(); }
        }
        return false;
    }
    bool load_standard_object_collision(std::uint16_t object_id, int model_id, const std::array<float,3>& position, const std::array<float,3>& rotation) {
        const auto names = standard_object_model(model_id); if (!names) return false;
        WorldObject object{model_id, 0, -1, names->first, names->second, 0, {{{1,0,0},{0,1,0},{0,0,1},{position[0],position[1],position[2]}}}};
        const auto yaw = rotation[2]*GameplayWorld::radians_per_degree; object.world[0] = {std::cos(yaw), std::sin(yaw), 0}; object.world[1] = {-std::sin(yaw), std::cos(yaw), 0};
        if (const auto* record=collision_library_.find_for(object))
            return world_->append_dynamic_collision(object_id,{record->bytes.data(),record->bytes.size()},object);
        return false;
    }
    void remove_dynamic_collision(std::uint16_t id) { world_->remove_dynamic_collision(id); }
    void clear_dynamic_collision() { world_->clear_dynamic_collision(); }
    static std::unique_ptr<GameplayFiles> discover(const std::string& root,
        std::array<double,3> spawn, unsigned interior, GameplayWorldLimits limits = {}) {
        const auto paths = discover_game_assets(root);
        return std::make_unique<GameplayFiles>(paths,spawn,interior,limits);
    }
private:
    void apply_vehicle_handling(VehicleState& state, std::string model) const {
        for (auto& c : model) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        const auto found = handling_cfg_.cars.find(model);
        if (found != handling_cfg_.cars.end()) state.handling.use_open_sa(found->second);
    }

    static void apply_original_wheels(VehicleState& state,const rw::Scene& scene,const sa::VehicleDef* def) {
        if(!state.handling.open_sa)return;
        // The reused dynamics are for four-wheel cars, not a bike/boat/aircraft solver.
        if(def&&def->type!="car"&&def->type!="mtruck"&&def->type!="quad") {state.handling.open_sa.reset();return;}
        const std::array<std::string,4> names{"wheel_lf_dummy","wheel_lb_dummy","wheel_rf_dummy","wheel_rb_dummy"};
        std::array<vp::V3,4> wheels{};
        std::array<bool,4> found{};
        for(const auto& frame:scene.frames)for(std::size_t i=0;i<4;++i)if(frame.name==names[i]) {
            if(found[i])return; // ambiguous original dummy; retain existing fallback
            const auto& p=frame.world[3];
            if(!std::all_of(p.begin(),p.end(),[](double x){return std::isfinite(x)&&std::abs(x)<20;}))return;
            wheels[i]={static_cast<float>(p[0]),static_cast<float>(p[1]),static_cast<float>(p[2])};found[i]=true;
        }
        if(!std::all_of(found.begin(),found.end(),[](bool x){return x;}))return;
        state.handling.open_sa_wheels=wheels;
        if(def&&std::isfinite(def->wheelScaleFront)&&std::isfinite(def->wheelScaleRear)&&
           def->wheelScaleFront>=0.1f&&def->wheelScaleFront<=4&&def->wheelScaleRear>=0.1f&&def->wheelScaleRear<=4)
            state.handling.open_sa_wheel_size=(def->wheelScaleFront+def->wheelScaleRear)*0.5f;
    }

    static void apply_original_seats(VehicleState& state,const rw::Scene& scene) {
        // Original car DFF dummies define seating, including low sports cars.
        // The front anchor is normally the right passenger seat; driver is
        // mirrored in VehiclePool. Never replace offsets from ambiguous frames.
        const auto unique=[&](const char* name)->std::optional<std::array<double,3>>{
            std::optional<std::array<double,3>> result;
            for(const auto& frame:scene.frames)if(frame.name==name){
                if(result)return {};
                const auto& p=frame.world[3];
                if(!std::all_of(p.begin(),p.end(),[](double v){return std::isfinite(v)&&std::abs(v)<10;}))return {};
                result=p;
            }
            return result;
        };
        if(auto front=unique("ped_frontseat")){
            (*front)[0]=std::abs((*front)[0]);state.set_seat(0,*front);
        }
        if(auto rear=unique("ped_backseat")){
            (*rear)[0]=std::abs((*rear)[0]);state.set_seat(2,*rear);
            (*rear)[0]=-(*rear)[0];state.set_seat(1,*rear);
        }
    }
    static rw::Mesh merge_vehicle(const rw::Scene& scene, const std::vector<rw::Texture>& textures) {
        rw::Mesh merged;
        merged.has_uv=true;merged.has_normals=true;
        std::set<std::string> frame_names;
        for(const auto& atomic:scene.atomics) {
            auto f=static_cast<std::int32_t>(atomic.frame);
            for(std::size_t depth=0;f>=0&&std::size_t(f)<scene.frames.size()&&depth<scene.frames.size();++depth) {
                const auto& frame=scene.frames[f];
                if(!frame.name.empty())frame_names.insert(frame.name);
                f=frame.parent;
            }
        }
        const auto is_wheel_dummy=[](const std::string& n){
            return n=="wheel_lf_dummy"||n=="wheel_lb_dummy"||n=="wheel_rf_dummy"||
                   n=="wheel_rb_dummy"||n=="wheel_lm_dummy"||n=="wheel_rm_dummy";
        };
        const rw::Atomic* wheel_template=nullptr;
        bool ambiguous_wheel=false;
        for(const auto& atomic:scene.atomics){
            const auto& frame=scene.frames.at(atomic.frame);
            if(frame.name!="wheel"||frame.parent<0||std::size_t(frame.parent)>=scene.frames.size()||
               !is_wheel_dummy(scene.frames[frame.parent].name))continue;
            if(wheel_template){ambiguous_wheel=true;break;}
            wheel_template=&atomic;
        }
        for(const auto& atomic:scene.atomics){
            bool damaged=false;
            auto f=static_cast<std::int32_t>(atomic.frame);
            for(std::size_t depth=0;f>=0&&std::size_t(f)<scene.frames.size()&&depth<scene.frames.size();++depth) {
                const auto& frame=scene.frames[f];
                const auto& n=frame.name;
                if(n.size()>4&&n.compare(n.size()-4,4,"_dam")==0&&frame_names.count(n.substr(0,n.size()-4)+"_ok")){damaged=true;break;}
                // GTA selects very-low geometry only at distance. Don't
                // render a second coarse chassis through the detailed one.
                if(n.size()>4&&n.compare(n.size()-4,4,"_vlo")==0&&frame_names.count(n.substr(0,n.size()-4))){damaged=true;break;}
                f=frame.parent;
            }
            if(damaged)continue;
            const auto& mesh=scene.meshes.at(atomic.mesh);
            const auto& frame=scene.frames.at(atomic.frame);
            std::vector<rw::Transform> transforms{frame.world};
            if(!ambiguous_wheel&&wheel_template==&atomic){
                const auto& source_dummy=scene.frames.at(frame.parent);
                std::set<std::string> destinations;
                for(const auto& target:scene.frames)if(is_wheel_dummy(target.name)&&
                   target.name!=source_dummy.name&&!frame_names.count(target.name)){
                    // Clone the original wheel atomic, not a generated shape.
                    // Distinct dummies preserve the genuine car proportions.
                    if(!destinations.insert(target.name).second)continue;
                    const auto x=target.world[3][0],sx=source_dummy.world[3][0];
                    auto local=frame.local;
                    const auto& a=source_dummy.world[0];const auto& b=target.world[0];
                    const auto alignment=a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
                    if(x*sx<0&&alignment>0.5)for(auto& c:local){c[0]=-c[0];c[1]=-c[1];}
                    auto basis=target.world;basis[3]={};
                    rw::Transform transform{};
                    for(unsigned i=0;i<3;++i)transform[i]=rw::transform_point(basis,local[i]);
                    transform[3]=rw::transform_point(target.world,local[3]);
                    transforms.push_back(transform);
                }
            }
            for(const auto& transform:transforms){
            if(merged.vertices.size()+mesh.vertices.size()>65536||
               merged.materials.size()+std::max<std::size_t>(1,mesh.materials.size())>65536||
               merged.triangles.size()+mesh.triangles.size()>1000000)
                throw std::runtime_error("Vehicle mesh exceeds limits");
            const auto base=merged.vertices.size(),material=merged.materials.size();
            merged.has_uv=merged.has_uv&&mesh.has_uv;
            merged.has_normals=false;
            for(auto v:mesh.vertices){
                const auto p=rw::transform_point(transform,{v.position[0],v.position[1],v.position[2]});
                for(unsigned k=0;k<3;++k){
                    if(!std::isfinite(p[k])||std::abs(p[k])>1000)throw std::runtime_error("Invalid vehicle geometry");
                    v.position[k]=static_cast<float>(p[k]);
                }
                merged.vertices.push_back(v);
            }
            for(auto t:mesh.triangles){
                for(auto& index:t.indices)index=static_cast<std::uint16_t>(index+base);
                t.material=static_cast<std::uint16_t>(material+(mesh.materials.empty()?0:t.material));
                merged.triangles.push_back(t);
            }
            if(mesh.materials.empty()) {
                merged.materials.push_back({textures.empty() ? "" : textures.front().name});
            } else {
                merged.materials.insert(merged.materials.end(),mesh.materials.begin(),mesh.materials.end());
            }
            }
        }
        if(merged.vertices.empty()||merged.triangles.empty())throw std::runtime_error("Empty vehicle");
        return merged;
    }
    void apply_carcols(rw::Mesh& mesh, std::uint8_t primary, std::uint8_t secondary) const {
        const auto a=carcols_.colour(primary), b=carcols_.colour(secondary);
        for (std::size_t i=0;i<mesh.vertices.size();++i) {
            const auto& c=(i&1)?b:a;
            mesh.vertices[i].color={c[0],c[1],c[2],255};
        }
    }

    void install_character(rw::Scene scene, std::vector<rw::Texture> textures) {
        world_->set_character(static_character_mesh(std::move(scene)),std::move(textures));
    }
    static rw::Mesh static_character_mesh(rw::Scene scene) {
        if (scene.atomics.size() != 1) throw std::runtime_error("Character requires one renderable atomic");
        const auto atomic = scene.atomics.front();
        auto mesh = std::move(scene.meshes.at(atomic.mesh));
        const auto& transform = scene.frames.at(atomic.frame).world;
        for (auto& vertex : mesh.vertices) {
            const auto p = rw::transform_point(transform,
                {vertex.position[0], vertex.position[1], vertex.position[2]});
            for (unsigned axis = 0; axis < 3; ++axis) {
                if (!std::isfinite(p[axis]) || std::abs(p[axis]) > 1000)
                    throw std::runtime_error("Invalid character vertex");
                vertex.position[axis] = static_cast<float>(p[axis]);
            }
        }
        return mesh;
    }

    static std::vector<std::uint8_t> read(const std::string& path,std::size_t cap) {
        std::ifstream file(path,std::ios::binary|std::ios::ate);
        const auto length=file.tellg();
        if(length<=0 || length>static_cast<std::streamoff>(cap))
            throw std::runtime_error("Invalid gameplay asset size");
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length));
        file.seekg(0);
        if(!file.read(reinterpret_cast<char*>(bytes.data()),length) ||
           file.peek()!=std::char_traits<char>::eof())
            throw std::runtime_error("Gameplay asset changed while reading");
        return bytes;
    }
    std::vector<std::unique_ptr<std::ifstream>> streams_;
    std::vector<std::unique_ptr<ImgArchive>> indexes_;
    HandlingCfg handling_cfg_;
    sa::IdeDb vehicle_definitions_;
    Carcols carcols_;
    CollisionLibrary collision_library_;
    std::unique_ptr<GameplayWorld> world_;
    EnvironmentData environment_;
};
}
