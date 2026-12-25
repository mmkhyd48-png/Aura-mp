#include "aura/world.hpp"

#include "BinaryIpl.h"
#include "TextData.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <sstream>
#include <set>
#include <optional>
#include <unordered_map>
#include <stdexcept>

namespace aura {
namespace {
constexpr std::size_t max_asset = 64 * 1024 * 1024;
constexpr std::size_t max_document = 16 * 1024 * 1024;

std::string asset_name(const std::string& name) {
    if (name.empty() || name.size() > 20 || name.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-()+") != std::string::npos) {
        throw std::runtime_error("Invalid IDE asset name");
    }
    return name;
}

WorldObject object_for(const sa::IdeDb& definitions, int id, unsigned interior, int lod,
                       const float* pos, const float* rot) {
    const auto* def = definitions.Find(id);
    // Animated map objects can be previewed in their bind pose until
    // per-object animation playback is available.
    const auto* anim = def ? nullptr : definitions.FindAnimatedObject(id);
    if (!def && !anim) throw std::runtime_error("IPL references missing IDE object " + std::to_string(id));
    const auto distance = def ? *std::max_element(def->drawDist, def->drawDist + def->meshCount)
                              : anim->drawDist;
    if (!std::isfinite(distance) || distance <= 0 || lod < -1 || interior > 255) {
        throw std::runtime_error("Invalid IPL placement metadata");
    }
    double norm = 0;
    for (unsigned i = 0; i < 4; ++i) norm += double(rot[i]) * rot[i];
    if (!std::isfinite(norm) || norm < 1e-12 ||
        !std::all_of(pos, pos + 3, [](float v) { return std::isfinite(v); })) {
        throw std::runtime_error("Invalid IPL transform");
    }
    // IPL stores the inverse of its world orientation.
    const auto length = std::sqrt(norm);
    const double x = -rot[0]/length, y = -rot[1]/length, z = -rot[2]/length, w = rot[3]/length;
    rw::Transform world{{
        {1-2*(y*y+z*z), 2*(x*y+z*w), 2*(x*z-y*w)},
        {2*(x*y-z*w), 1-2*(x*x+z*z), 2*(y*z+x*w)},
        {2*(x*z+y*w), 2*(y*z-x*w), 1-2*(x*x+y*y)},
        {pos[0],pos[1],pos[2]}
    }};
    return {id, interior, lod, asset_name(def ? def->model : anim->model), asset_name(def ? def->txd : anim->txd), distance, world};
}

std::vector<std::uint8_t> payload(std::istream& input, const ImgArchive& archive,
                                  const std::string& name, unsigned type) {
    const auto* entry = archive.find(name);
    if (!entry || entry->stored_bytes < 12 || entry->stored_bytes > max_asset ||
        entry->offset > std::uint64_t(std::numeric_limits<std::streamoff>::max())) {
        throw std::runtime_error("Unavailable IMG asset: " + name);
    }
    input.seekg(static_cast<std::streamoff>(entry->offset));
    std::vector<std::uint8_t> bytes(entry->stored_bytes);
    if (!input.read(reinterpret_cast<char*>(bytes.data()), bytes.size())) {
        throw std::runtime_error("Truncated IMG asset: " + name);
    }
    rw::Chunks chunks({bytes.data(), bytes.size()});
    rw::Chunk root;
    if (!chunks.next(root) || root.type != type) throw std::runtime_error("Unexpected IMG asset type: " + name);
    // IMG sectors may contain padding beyond the top-level RenderWare chunk.
    bytes.resize(12 + root.payload.size);
    return bytes;
}
}

WorldDocument read_world_document(std::string_view ide, rw::Bytes ipl) {
    if (ide.empty() || ide.size() > max_document || !ipl.data || !ipl.size || ipl.size > max_document) {
        throw std::runtime_error("World document size outside limits");
    }
    sa::IdeDb definitions;
    std::istringstream ide_stream{std::string(ide)};
    if (!definitions.Load(ide_stream) || definitions.Stats().badLines) {
        throw std::runtime_error("Malformed IDE document");
    }

    WorldDocument document;
    auto& result = document.objects;
    for (const auto& [child, parent] : definitions.TxdParents()) {
        document.texture_parents.emplace(asset_name(child), asset_name(parent));
    }
    if (ipl.size >= 4 && std::memcmp(ipl.data, "bnry", 4) == 0) {
        sa::BinaryIpl binary;
        const char* error = nullptr;
        if (!sa::ParseBinaryIpl(ipl.data, ipl.size, binary, &error)) throw std::runtime_error(error);
        result.reserve(binary.insts.size());
        for (const auto& row : binary.insts) {
            result.push_back(object_for(definitions, row.modelId, row.flags & 255, row.lodIndex, row.pos, row.rot));
        }
    } else {
        sa::IplText text;
        bool binary = false;
        std::istringstream input{std::string(reinterpret_cast<const char*>(ipl.data), ipl.size)};
        if (!sa::LoadIplText(input, text, binary) || binary || text.badLines) {
            throw std::runtime_error("Malformed text IPL document");
        }
        result.reserve(text.insts.size());
        for (const auto& row : text.insts) {
            // Text IPL packs area/interior in the low byte and entity flags
            // in the higher bits, just like the binary streaming format.
            if (row.interior < 0) throw std::runtime_error("Invalid IPL placement flags");
            result.push_back(object_for(definitions, row.id,
                static_cast<unsigned>(row.interior) & 255u, row.lod, row.pos, row.rot));
        }
    }
    return document;
}

std::vector<WorldObject> read_world_objects(std::string_view ide, rw::Bytes ipl) {
    return read_world_document(ide, ipl).objects;
}

std::vector<WorldObject> assemble_world_sections(std::vector<WorldObject> parent,
    std::vector<std::vector<WorldObject>> streamed) {
    const auto parent_count = parent.size();
    const auto validate = [parent_count](const WorldObject& row) {
        if (row.lod < -1 || (row.lod >= 0 && std::size_t(row.lod) >= parent_count)) {
            throw std::runtime_error("LOD index is outside its parent IPL");
        }
    };
    for (const auto& row : parent) validate(row);
    // Track each parent chain independently of file ordering.
    std::vector<unsigned char> state(parent_count);
    std::vector<std::size_t> chain;
    for (std::size_t root = 0; root < parent_count; ++root) {
        auto index = root;
        while (index < parent_count && state[index] != 2) {
            if (state[index] == 1) throw std::runtime_error("Cyclic parent IPL LOD chain");
            state[index] = 1;
            chain.push_back(index);
            const auto lod = parent[index].lod;
            index = lod < 0 ? parent_count : static_cast<std::size_t>(lod);
        }
        for (const auto child : chain) state[child] = 2;
        chain.clear();
    }
    for (auto& part : streamed) {
        for (auto& row : part) {
            validate(row);
            parent.push_back(std::move(row));
        }
    }
    return parent;
}

std::map<std::string,ModelVisualBounds> read_model_visual_bounds(std::string_view text) {
    if(text.size()>2*1024*1024)throw std::runtime_error("Visual bounds file exceeds limit");
    std::istringstream input{std::string(text)};
    std::map<std::string,ModelVisualBounds> result;
    std::string line;
    while(std::getline(input,line)) {
        if(line.size()>128||result.size()>=20000)throw std::runtime_error("Visual bounds index exceeds limit");
        std::istringstream row(line);
        std::string key,extra;ModelVisualBounds b;
        if(!(row>>key>>b.center[0]>>b.center[1]>>b.center[2]>>b.radius)||row>>extra||
           !std::isfinite(b.radius)||b.radius<=0||b.radius>10000||
           !std::all_of(b.center.begin(),b.center.end(),[](double v){return std::isfinite(v)&&std::abs(v)<=10000;}))
            throw std::runtime_error("Invalid visual bounds record");
        key=asset_name(key);
        for(auto& c:key)if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');
        if(!result.emplace(key,b).second)throw std::runtime_error("Duplicate visual bounds model");
    }
    return result;
}

std::vector<std::size_t> visible_world_objects(const std::vector<WorldObject>& objects,
    std::array<double, 3> eye, unsigned interior, double radius, std::size_t limit, bool keep_lod_fallbacks,
    std::array<double,2> view_forward) {
    if (!std::isfinite(radius) || radius <= 0 ||
        !std::all_of(eye.begin(), eye.end(), [](double v) { return std::isfinite(v); })) {
        throw std::runtime_error("Invalid world selection range");
    }
    const auto view_length=std::hypot(view_forward[0],view_forward[1]);
    const bool directional=std::isfinite(view_length)&&view_length>0.001;
    if(directional){view_forward[0]/=view_length;view_forward[1]/=view_length;}
    // Retain all nearby scenery. Beyond the local ring, favor assets
    // intersecting the view direction rather than spending most of the
    // fixed object budget behind the player. This is a soft ranking, not
    // a hard cull; large bounding spheres also retain their original reach.
    auto score=[&](double distance,const std::array<double,3>& p,double bounds) {
        if(!directional||distance<35)return distance;
        const auto dx=p[0]-eye[0],dy=p[1]-eye[1],horizontal=std::hypot(dx,dy);
        if(horizontal<=0.001)return distance;
        const auto dot=(dx*view_forward[0]+dy*view_forward[1])/horizontal;
        const auto angular_extent=std::clamp(bounds/horizontal,0.0,1.0);
        return distance + radius*0.75*std::max(0.0,0.45-dot-angular_extent);
    };
    std::vector<std::pair<double, std::size_t>> candidates, far_lods;
    std::vector<unsigned> linked(objects.size()), detailed(objects.size());
    for(std::size_t i=0;i<objects.size();++i) {
        const auto& item=objects[i];
        if(item.interior==interior&&item.lod>=0&&std::size_t(item.lod)<objects.size()&&
           std::size_t(item.lod)!=i&&objects[item.lod].interior==interior)++linked[item.lod];
    }
    for (std::size_t i = 0; i < objects.size(); ++i) {
        const auto& item = objects[i];
        if (item.interior != interior) continue;
        const bool link = item.lod >= 0 && std::size_t(item.lod) < objects.size() &&
            std::size_t(item.lod) != i && objects[item.lod].interior == interior;
        const bool bounded=std::isfinite(item.visual_radius)&&item.visual_radius>0&&
            std::all_of(item.visual_center.begin(),item.visual_center.end(),[](double v){return std::isfinite(v);});
        const auto& p = bounded?item.visual_center:item.world[3];
        const auto distance = std::max(0.0,std::hypot(p[0]-eye[0], p[1]-eye[1], p[2]-eye[2])-(bounded?item.visual_radius:0));
        if (distance > std::min(radius, item.draw_distance)) {
            // Original linked LOD models give the far view inexpensive
            // coverage without pulling distant high-detail meshes into RAM.
            if(keep_lod_fallbacks&&linked[i]&&distance<=std::min({radius*3.0,1000.0,item.draw_distance}))
                far_lods.emplace_back(score(distance,p,bounded?item.visual_radius:0),i);
            continue;
        }
        if (link) ++detailed[item.lod];
        candidates.emplace_back(score(distance,p,bounded?item.visual_radius:0), i);
    }
    if(!keep_lod_fallbacks)candidates.erase(std::remove_if(candidates.begin(), candidates.end(), [&](const auto& entry) {
        const auto i = entry.second;
        return linked[i] && linked[i] == detailed[i];
    }), candidates.end());
    const auto far_reserved=std::min(far_lods.size(),limit/4);
    const auto near_count=std::min(candidates.size(),limit-far_reserved);
    const auto far_count=std::min(far_lods.size(),limit-near_count);
    std::partial_sort(candidates.begin(),candidates.begin()+near_count,candidates.end());
    std::partial_sort(far_lods.begin(),far_lods.begin()+far_count,far_lods.end());
    std::vector<std::size_t> visible;visible.reserve(near_count+far_count);
    for(std::size_t i=0;i<near_count;++i)visible.push_back(candidates[i].second);
    for(std::size_t i=0;i<far_count;++i)visible.push_back(far_lods[i].second);
    return visible;
}

WorldAsset read_world_asset(std::istream& img, const ImgArchive& archive, const WorldObject& object) {
    const auto dff = payload(img, archive, object.model + ".dff", 0x10);
    const auto txd = payload(img, archive, object.dictionary + ".txd", 0x16);
    auto scene = rw::read_dff_scene({dff.data(), dff.size()});
    auto basis = object.world;
    basis[3] = {};
    for (auto& frame : scene.frames) {
        frame.world[3] = rw::transform_point(object.world, frame.world[3]);
        for (unsigned i = 0; i < 3; ++i) {
            frame.world[i] = rw::transform_point(basis, frame.world[i]);
        }
    }
    return {std::move(scene), rw::read_txd({txd.data(), txd.size()})};
}
namespace {
std::string folded_asset(std::string name) {
    for (auto& c : name) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return name;
}

std::vector<std::uint8_t> find_payload(const std::vector<WorldArchiveSource>& sources,
                                       const std::string& name, unsigned type) {
    for (const auto& source : sources) {
        if (source.index.get().find(name)) {
            return payload(source.stream.get(), source.index.get(), name, type);
        }
    }
    throw std::runtime_error("Unavailable world asset: " + name);
}

std::vector<rw::Texture> read_dictionary_chain(const std::vector<WorldArchiveSource>& sources,
    const TextureParents& parents, std::string dictionary) {
    constexpr std::size_t max_chain_bytes = 128 * 1024 * 1024;
    std::set<std::string> visited, seen_names;
    std::vector<rw::Texture> result;
    std::size_t bytes = 0;
    for (;;) {
        if (visited.size() >= 32 || !visited.insert(dictionary).second) {
            throw std::runtime_error("Invalid TXD parent chain");
        }
        const auto source = find_payload(sources, dictionary + ".txd", 0x16);
        for (auto& texture : rw::read_txd({source.data(), source.size()})) {
            if (!seen_names.insert(folded_asset(texture.name)).second) continue;
            if (texture.rgba.size() > max_chain_bytes - bytes) {
                throw std::runtime_error("TXD parent chain exceeds decoded budget");
            }
            bytes += texture.rgba.size();
            result.push_back(std::move(texture));
        }
        const auto parent = parents.find(dictionary);
        if (parent == parents.end()) return result;
        dictionary = folded_asset(asset_name(parent->second));
    }
}

// Account for decoded payload storage. Allocator overhead and temporary decoding
// buffers are outside this resident budget.
std::size_t resident_size(const WorldAsset& asset) {
    std::size_t size = sizeof(asset) + asset.scene.frames.size() * sizeof(rw::Frame)
        + asset.scene.atomics.size() * sizeof(rw::Atomic);
    for (const auto& mesh : asset.scene.meshes) {
        size += sizeof(mesh) + mesh.vertices.size() * sizeof(rw::Vertex)
            + mesh.triangles.size() * sizeof(rw::Triangle);
        for (const auto& material : mesh.materials) size += sizeof(material) + material.texture.size();
    }
    for (const auto& texture : asset.textures) size += sizeof(texture) + texture.name.size() + texture.rgba.size();
    return size;
}
}

void WorldWindow::update(const std::vector<WorldObject>& objects, std::array<double, 3> eye,
                         unsigned interior, double radius, std::size_t object_limit,
                         std::size_t load_limit, std::size_t decoded_byte_budget,
                         std::array<double,2> view_forward) {
    // Keep a small hysteresis ring around the visible radius so camera jitter does
    // not repeatedly load/unload assets at the boundary. Residents are still
    // capped by object_limit; the ring only warms the bounded cache.
    const auto wanted = visible_world_objects(objects, eye, interior, radius * 1.15, object_limit, true, view_forward);
    std::map<Key, Cached> next;
    std::set<Key> over_budget;
    std::vector<WorldResident> visible;
    std::size_t bytes = 0;
    for (const auto index : wanted) {
        const auto& object = objects[index];
        const Key key{folded_asset(object.model), folded_asset(object.dictionary)};
        auto selected = next.find(key);
        if (selected == next.end()) {
            if (over_budget.count(key)) continue;
            Cached resource{};
            const auto old = cache_.find(key);
            if (old != cache_.end()) {
                resource = old->second;
            } else {
                if (!load_limit || bytes >= decoded_byte_budget) continue;
                --load_limit;
                const auto dff = find_payload(sources_, key.first + ".dff", 0x10);
                auto loaded = std::make_shared<WorldAsset>(WorldAsset{
                    rw::read_dff_scene({dff.data(), dff.size()}),
                    read_dictionary_chain(sources_, parents_, key.second)});
                resource = {loaded, resident_size(*loaded)};
            }
            if (resource.bytes > decoded_byte_budget - bytes) {
                over_budget.insert(key);
                continue;
            }
            bytes += resource.bytes;
            selected = next.emplace(key, std::move(resource)).first;
        }
        visible.push_back({index, selected->second.asset.get()});
    }
    // Retain previously decoded assets only while the complete decoded cache
    // remains inside the caller-provided budget.  The previous implementation
    // allowed one additional budget of hidden assets and reported only the
    // visible subset through decoded_bytes(), which made memory pressure
    // handling and diagnostics inaccurate.
    std::size_t retained = bytes;
    for (const auto& [key, resource] : cache_) {
        if (next.count(key) || resource.bytes > decoded_byte_budget ||
            retained > decoded_byte_budget - resource.bytes) continue;
        next.emplace(key, resource);
        retained += resource.bytes;
    }
    // A detail group is only ready when all of its actual child assets
    // are decoded and retained. Before this point, keep the original LOD
    // coverage rather than deleting it on distance checks alone.
    std::vector<unsigned> linked(objects.size()), loaded(objects.size());
    std::vector<bool> resident(objects.size(),false);
    for(const auto& item:visible)resident[item.object]=true;
    for(std::size_t i=0;i<objects.size();++i) {
        const auto parent=objects[i].lod;
        if(objects[i].interior!=interior||parent<0||std::size_t(parent)>=objects.size()||
           std::size_t(parent)==i||objects[parent].interior!=interior)continue;
        ++linked[parent];if(resident[i])++loaded[parent];
    }
    visible.erase(std::remove_if(visible.begin(),visible.end(),[&](const WorldResident& r) {
        const auto i=r.object;
        if(linked[i]&&linked[i]==loaded[i])return true;
        auto parent=objects[i].lod;
        for(unsigned level=0;level<32&&parent>=0&&std::size_t(parent)<objects.size();++level) {
            if(resident[parent]&&linked[parent]>loaded[parent])return true;
            parent=objects[parent].lod;
        }
        return false;
    }),visible.end());
    cache_.swap(next);
    residents_.swap(visible);
    // Include retained, non-visible assets: this is the actual decoded memory
    // owned by the window and is the value used by memory diagnostics.
    decoded_bytes_ = retained;
}

const WorldAsset* WorldWindow::find_model_asset(int model_id) const {
    const auto key = folded_asset(std::to_string(model_id));
    for (const auto& [name, cached] : cache_) if (name.first == key) return cached.asset.get();
    return nullptr;
}
PreviewScene WorldWindow::prepare_preview(const std::vector<WorldObject>& objects,
                                          const PreviewCamera* camera) const {
    rw::Scene scene;
    std::vector<rw::Texture> textures;
    std::map<const WorldAsset*, std::uint32_t> mesh_bases;
    std::unordered_map<std::uint64_t,std::vector<std::size_t>> shared_textures;
    constexpr std::size_t max_preview_atomics = 65536;
    // Reserve the submission containers once per frame from the already-bounded
    // resident set.  This avoids repeated growth/copy cycles for streamed
    // scenes while keeping the reservation proportional to the object cap.
    scene.meshes.reserve(residents_.size());
    scene.frames.reserve(std::min(max_preview_atomics, residents_.size() * 8));
    scene.atomics.reserve(std::min(max_preview_atomics, residents_.size() * 8));
    textures.reserve(residents_.size() * 2);
    for (const auto& resident : residents_) {
        const auto& asset = *resident.asset;
        const auto& placement = objects.at(resident.object).world;
        if (asset.scene.atomics.size() > max_preview_atomics - scene.atomics.size()) {
            throw std::runtime_error("World preview atomic budget exceeded");
        }
        const auto [base, inserted] = mesh_bases.emplace(resident.asset, scene.meshes.size());
        if (inserted) {
            // Qualify dictionary-local names with stable model/dictionary
            // keys, not the changing distance-sorted resident index. Reuse
            // byte-identical textures across different model dictionaries.
            const auto& object = objects.at(resident.object);
            const auto prefix = folded_asset(object.model) + ":" + folded_asset(object.dictionary) + ":";
            std::map<std::string,std::string> remap;
            for (const auto& texture : asset.textures) {
                const auto local = folded_asset(texture.name);
                std::optional<std::size_t> match;
                if (texture.content_hash) {
                    for (const auto index : shared_textures[texture.content_hash]) {
                        const auto& old = textures[index];
                        if (old.width == texture.width && old.height == texture.height &&
                            old.rgba == texture.rgba) { match = index; break; }
                    }
                }
                if (!match) {
                    match = textures.size();
                    auto copy = texture; copy.name = prefix + local;
                    textures.push_back(std::move(copy));
                    if (texture.content_hash) shared_textures[texture.content_hash].push_back(*match);
                }
                remap.emplace(local,textures[*match].name);
            }
            const auto qualify = [&](const std::string& name) {
                const auto local=folded_asset(name);
                const auto it=remap.find(local);
                return it==remap.end() ? prefix+local : it->second;
            };
            for (auto mesh : asset.scene.meshes) {
                if (mesh.materials.empty()) {
                    mesh.materials.push_back({asset.textures.empty() ? "" :
                        qualify(asset.textures.front().name)});
                    for (auto& triangle : mesh.triangles) triangle.material = 0;
                } else {
                    for (auto& material : mesh.materials) {
                        if (!material.texture.empty()) material.texture = qualify(material.texture);
                    }
                }
                scene.meshes.push_back(std::move(mesh));
            }
        }
        auto basis = placement;
        basis[3] = {};
        for (const auto& atomic : asset.scene.atomics) {
            auto world = asset.scene.frames.at(atomic.frame).world;
            world[3] = rw::transform_point(placement, world[3]);
            for (unsigned i = 0; i < 3; ++i) world[i] = rw::transform_point(basis, world[i]);
            const auto frame = static_cast<std::uint32_t>(scene.frames.size());
            scene.frames.push_back({world, world, -1});
            scene.atomics.push_back({frame, base->second + atomic.mesh, atomic.flags});
        }
    }
    return make_preview_scene(scene, std::move(textures), camera, lighting_);
}
PreviewScene preview_world_files(const std::string& ide, const std::string& ipl,
                                 const std::string& img) {
    const auto read_document = [](const std::string& filename) {
        std::ifstream file(filename, std::ios::binary | std::ios::ate);
        const auto length = file.tellg();
        if (length <= 0 || length > static_cast<std::streamoff>(max_document)) {
            throw std::runtime_error("IDE/IPL document must be readable and at most 16 MiB");
        }
        std::string data(static_cast<std::size_t>(length), '\0');
        file.seekg(0);
        if (!file.read(data.data(), length) || file.peek() != std::char_traits<char>::eof()) {
            throw std::runtime_error("World document changed while reading");
        }
        return data;
    };
    const auto definitions = read_document(ide);
    const auto placements = read_document(ipl);
    const auto document = read_world_document(definitions,
        {reinterpret_cast<const std::uint8_t*>(placements.data()), placements.size()});
    if (document.objects.empty()) throw std::runtime_error("IPL contains no object placements");
    std::ifstream archive_stream(img, std::ios::binary);
    const auto archive = ImgArchive::parse(archive_stream);
    auto objects = document.objects;
    if (placements.compare(0, 4, "bnry") == 0) {
        // A single binary section does not include its text parent's placement list.
        for (auto& object : objects) object.lod = -1;
    } else {
        objects = assemble_world_sections(std::move(objects), {});
    }
    const auto& first = objects.front();
    WorldWindow window({{archive_stream, archive}}, document.texture_parents);
    window.update(objects, first.world[3], first.interior, 150, 64, 64, 96 * 1024 * 1024);
    if (window.residents().empty()) throw std::runtime_error("No world objects fit the preview budget");
    return window.prepare_preview(objects);
}
}  // namespace aura
