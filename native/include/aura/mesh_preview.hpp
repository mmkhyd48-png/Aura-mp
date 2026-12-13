#pragma once
#include "aura/renderware.hpp"

namespace aura {
// Packed x, y, u, v floats for a flat, aspect-fitted inspection view.
std::vector<float> preview_vertices(const rw::Mesh& mesh, double aspect);
struct PreviewBatch {
    std::size_t texture;
    std::vector<float> vertices;
};
struct PreviewScene {
    std::vector<rw::Texture> textures;
    std::vector<PreviewBatch> batches;
};
PreviewScene make_preview_scene(const rw::Scene& scene, std::vector<rw::Texture> textures);
std::vector<float> fit_preview_batch(const PreviewBatch& batch, double aspect);
bool valid_preview_texture(const rw::Texture& texture);
}
