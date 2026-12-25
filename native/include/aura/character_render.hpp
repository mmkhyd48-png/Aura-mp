#pragma once
#include "aura/mesh_preview.hpp"
#include <cmath>
#include <stdexcept>
#include <utility>
namespace aura {
// Project a local character mesh with the same camera as the world.
inline PreviewScene character_preview(rw::Mesh mesh, std::vector<rw::Texture> textures,
    const std::array<double,3>& feet,double yaw,const PreviewCamera& camera) {
    if(!std::isfinite(yaw))throw std::runtime_error("Invalid character yaw");
    for(auto v:feet)if(!std::isfinite(v))throw std::runtime_error("Invalid character position");
    const double c=std::cos(yaw),s=std::sin(yaw);
    rw::Transform transform{{{c,s,0},{-s,c,0},{0,0,1},feet}};
    rw::Scene scene;
    scene.meshes.push_back(std::move(mesh));
    scene.frames.push_back({transform,transform,-1});
    scene.atomics.push_back({0,0,0});
    return make_preview_scene(scene,std::move(textures),&camera);
}
// Original pedestrian locomotion is +Y forward; controller heading zero
// means +X. Keep this correction separate from generic object/vehicle meshes.
inline PreviewScene pedestrian_preview(rw::Mesh mesh,std::vector<rw::Texture> textures,
    const std::array<double,3>& feet,double heading,const PreviewCamera& camera) {
    return character_preview(std::move(mesh),std::move(textures),feet,heading-1.5707963267948966,camera);
}
inline void append_character_preview(PreviewScene& world,PreviewScene character) {
    const auto offset=world.textures.size();
    for(const auto& batch:character.batches)
        if(batch.texture>=character.textures.size())throw std::runtime_error("Invalid character texture index");
    world.textures.reserve(offset+character.textures.size());
    world.batches.reserve(world.batches.size()+character.batches.size());
    for(auto& texture:character.textures)world.textures.push_back(std::move(texture));
    for(auto& batch:character.batches){batch.texture+=offset;world.batches.push_back(std::move(batch));}
}
}
