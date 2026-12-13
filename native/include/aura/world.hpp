#pragma once
#include "aura/img_archive.hpp"
#include "aura/renderware.hpp"

#include <string_view>

namespace aura {
struct WorldObject {
    int id;
    unsigned interior;
    int lod;
    std::string model;
    std::string dictionary;
    double draw_distance;
    rw::Transform world;
};

struct WorldAsset {
    rw::Scene scene;
    std::vector<rw::Texture> textures;
};

// LOD indices are retained verbatim. Binary IPL indices refer to the parent IPL.
std::vector<WorldObject> read_world_objects(std::string_view ide, rw::Bytes ipl);
std::vector<std::size_t> visible_world_objects(const std::vector<WorldObject>& objects,
    std::array<double, 3> eye, unsigned interior, double radius, std::size_t limit);
WorldAsset read_world_asset(std::istream& img, const ImgArchive& archive, const WorldObject& object);
}  // namespace aura
