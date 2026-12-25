#pragma once
#include "aura/img_archive.hpp"
#include "aura/mesh_preview.hpp"

#include <string_view>
#include <functional>
#include <memory>
#include <utility>
#include <map>

namespace aura {
struct WorldObject {
    int id;
    unsigned interior;
    int lod;
    std::string model;
    std::string dictionary;
    double draw_distance;
    rw::Transform world;
    // Optional original collision sphere in world coordinates. Large terrain
    // pieces may overlap the camera while their placement origin is distant.
    std::array<double,3> visual_center{};
    double visual_radius=0;
};

struct ModelVisualBounds { std::array<double,3> center{}; double radius=0; };
std::map<std::string,ModelVisualBounds> read_model_visual_bounds(std::string_view text);

using TextureParents = std::map<std::string, std::string>;
struct WorldDocument {
    std::vector<WorldObject> objects;
    TextureParents texture_parents;
};

struct WorldAsset {
    rw::Scene scene;
    std::vector<rw::Texture> textures;
};

// LOD indices are retained verbatim. Binary IPL indices refer to the parent IPL.
WorldDocument read_world_document(std::string_view ide, rw::Bytes ipl);
std::vector<WorldObject> read_world_objects(std::string_view ide, rw::Bytes ipl);
// Parent text rows precede binary streaming rows. Their LOD indices refer to the
// parent rows in the same order as the supplied text IPL.
std::vector<WorldObject> assemble_world_sections(std::vector<WorldObject> parent,
    std::vector<std::vector<WorldObject>> streamed);
std::vector<std::size_t> visible_world_objects(const std::vector<WorldObject>& objects,
    std::array<double, 3> eye, unsigned interior, double radius, std::size_t limit,
    bool keep_lod_fallbacks = false, std::array<double,2> view_forward = {});
WorldAsset read_world_asset(std::istream& img, const ImgArchive& archive, const WorldObject& object);
struct WorldArchiveSource {
    std::reference_wrapper<std::istream> stream;
    std::reference_wrapper<const ImgArchive> index;
};

struct WorldResident {
    std::size_t object;
    const WorldAsset* asset;
};

// Keep archives and their streams alive for the window's lifetime. Asset pointers
// are valid until the next successful update. Geometry is stored in model space.
class WorldWindow {
public:
    explicit WorldWindow(std::vector<WorldArchiveSource> sources, TextureParents parents = {})
        : sources_(std::move(sources)), parents_(std::move(parents)) {}
    void set_lighting(PreviewLighting lighting) { lighting_ = lighting; }
    void update(const std::vector<WorldObject>& objects, std::array<double, 3> eye,
                unsigned interior, double radius, std::size_t object_limit,
                std::size_t load_limit, std::size_t decoded_byte_budget,
                std::array<double,2> view_forward = {});
    PreviewScene prepare_preview(const std::vector<WorldObject>& objects,
                                 const PreviewCamera* camera = nullptr) const;
    const std::vector<WorldResident>& residents() const { return residents_; }
    std::size_t decoded_bytes() const { return decoded_bytes_; }
    // Drop nonresident decoded assets under memory pressure; archives remain
    // available and the next streaming update reloads what is visible.
    void trim_memory() noexcept { residents_.clear(); cache_.clear(); decoded_bytes_ = 0; }
    const WorldAsset* find_model_asset(int model_id) const;
private:
    struct Cached {
        std::shared_ptr<const WorldAsset> asset;
        std::size_t bytes;
    };
    using Key = std::pair<std::string, std::string>;
    std::vector<WorldArchiveSource> sources_;
    TextureParents parents_;
    std::map<Key, Cached> cache_;
    std::vector<WorldResident> residents_;
    std::size_t decoded_bytes_ = 0;
    PreviewLighting lighting_{};
};
PreviewScene preview_world_files(const std::string& ide, const std::string& ipl,
                                 const std::string& img);
}  // namespace aura
