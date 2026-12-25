#pragma once
#include "aura/renderware.hpp"
namespace sa { struct WaterPoly; }

namespace aura {
// Packed x, y, u, v floats for a flat, aspect-fitted inspection view.
std::vector<float> preview_vertices(const rw::Mesh& mesh, double aspect);
// Interleaved clip XYZW, UV, lighting factor and padding. Clip depth is OpenGL-style.
inline constexpr std::size_t preview_vertex_floats = 8;
struct PreviewBatch {
    std::size_t texture;
    std::vector<float> vertices;
};
struct PreviewLighting {
    float ambient = 0.35f, directional = 0.65f;
    std::array<float,3> sky_top{0.18f,0.32f,0.62f};
    std::array<float,3> sky_bottom{0.62f,0.72f,0.88f};
    float water_phase = 0;
    std::array<float,3> fog_color{0.62f,0.72f,0.88f};
    float fog_density = 0.0025f;
    // Direction from a surface toward the approximate world sun.
    std::array<float,3> light_direction{0.35f,0.4f,0.85f};
};
struct PreviewScene {
    std::vector<rw::Texture> textures;
    std::vector<PreviewBatch> batches;
    PreviewLighting lighting{};
    // Water triangles in the same clip-space vertex layout as world batches.
    std::vector<float> water_vertices;
};
std::vector<float> build_water_surface(const std::vector<sa::WaterPoly>& polygons,
                                       std::size_t max_polygons = 512);
struct PreviewCamera {
    std::array<double, 3> eye;
    std::array<double, 3> target;
    std::array<double, 3> up{0, 0, 1};
    double fov_degrees = 60;
    double near_plane = 0.1;
    double far_plane = 500;
};
std::vector<float> project_water_surface(const std::vector<float>& water, const PreviewCamera& camera, PreviewLighting lighting = {});
// Without a camera, frame the model from its two largest axes.
PreviewScene make_preview_scene(const rw::Scene& scene, std::vector<rw::Texture> textures,
                                const PreviewCamera* camera = nullptr,
                                PreviewLighting lighting = {});
std::vector<float> fit_preview_batch(const PreviewBatch& batch, double aspect);
bool valid_preview_texture(const rw::Texture& texture);
}
