#include "aura/mesh_preview.hpp"
#include "aura/water_geometry.hpp"
#include "../third_party/opensa/WaterDat.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <limits>
#include <stdexcept>
#include <utility>

namespace aura {
std::vector<float> build_water_surface(const std::vector<sa::WaterPoly>& polygons,
                                       std::size_t max_polygons) {
    std::vector<float> out;
    const auto count = std::min(max_polygons, polygons.size());
    for (std::size_t p = 0; p < count; ++p) {
        const auto& poly = polygons[p];
        if (poly.n < 3 || poly.n > 4) continue;
        bool finite = true;
        for (int i = 0; i < poly.n; ++i) {
            finite = finite && std::isfinite(poly.x[i]) && std::isfinite(poly.y[i]) &&
                std::isfinite(poly.z[i]) && std::isfinite(poly.flowX[i]) && std::isfinite(poly.flowY[i]);
        }
        if (!finite) continue;
        const auto emit = [&](int i) {
            out.push_back(poly.x[i]); out.push_back(poly.y[i]); out.push_back(poly.z[i]);
            out.push_back(poly.flowX[i]); out.push_back(poly.flowY[i]);
        };
        const auto indices=water_triangle_indices(poly);
        for(int index:indices) if(index>=0) emit(index);
    }
    return out;
}
std::vector<float> preview_vertices(const rw::Mesh& mesh, double aspect) {
    if (mesh.vertices.empty() || mesh.triangles.empty() || mesh.vertices.size() > 65536 ||
        mesh.triangles.size() > 1000000 || !std::isfinite(aspect) || aspect <= 0) {
        throw std::runtime_error("Invalid preview mesh or viewport");
    }
    auto low = mesh.vertices.front().position;
    auto high = low;
    for (const auto& vertex : mesh.vertices) {
        for (unsigned axis = 0; axis < 3; ++axis) {
            if (!std::isfinite(vertex.position[axis])) throw std::runtime_error("Invalid position");
            low[axis] = std::min(low[axis], vertex.position[axis]);
            high[axis] = std::max(high[axis], vertex.position[axis]);
        }
    }
    std::array<double, 3> span{};
    for (unsigned axis = 0; axis < 3; ++axis) span[axis] = double(high[axis]) - low[axis];
    std::array<unsigned, 3> axes{0, 1, 2};
    std::stable_sort(axes.begin(), axes.end(), [&](unsigned a, unsigned b) {
        return span[a] > span[b];
    });
    auto x = std::min(axes[0], axes[1]), y = std::max(axes[0], axes[1]);
    const double scale = std::max(span[x] / aspect, span[y]);
    if (!std::isfinite(scale) || scale <= 0) throw std::runtime_error("Degenerate preview mesh");
    const double center_x = (double(low[x]) + high[x]) / 2;
    const double center_y = (double(low[y]) + high[y]) / 2;
    std::vector<float> result;
    result.reserve(mesh.triangles.size() * 12);
    for (const auto& triangle : mesh.triangles) {
        for (auto index : triangle.indices) {
            if (index >= mesh.vertices.size()) throw std::runtime_error("Invalid preview index");
            const auto& vertex = mesh.vertices[index];
            if (!std::isfinite(vertex.uv[0]) || !std::isfinite(vertex.uv[1])) {
                throw std::runtime_error("Invalid preview UV");
            }
            result.insert(result.end(), {
                static_cast<float>((vertex.position[x] - center_x) / scale / aspect * 1.8),
                static_cast<float>((vertex.position[y] - center_y) / scale * 1.8),
                vertex.uv[0], vertex.uv[1]});
        }
    }
    return result;
}

bool valid_preview_texture(const rw::Texture& texture) {
    return texture.width && texture.height && texture.width <= 4096 && texture.height <= 4096 &&
        texture.rgba.size() == std::size_t(texture.width) * texture.height * 4;
}
}


namespace aura {
namespace {
using Vec = std::array<double, 3>;

Vec subtract(const Vec& a, const Vec& b) {
    return {a[0]-b[0], a[1]-b[1], a[2]-b[2]};
}
Vec cross(const Vec& a, const Vec& b) {
    return {a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]};
}
double dot(const Vec& a, const Vec& b) {
    return a[0]*b[0] + a[1]*b[1] + a[2]*b[2];
}
Vec unit(Vec value) {
    const auto length = std::hypot(value[0], value[1], value[2]);
    if (!std::isfinite(length) || length < 1e-12) throw std::runtime_error("Invalid preview camera basis");
    for (auto& component : value) component /= length;
    return value;
}

struct CameraBasis {
    Vec forward{}, right{}, up{};
    double focal = 0, near = 0.1, far = 5;
};

CameraBasis camera_basis(const PreviewCamera& camera) {
    if (!(camera.fov_degrees > 1 && camera.fov_degrees < 179) ||
        !(camera.near_plane > 0 && camera.far_plane > camera.near_plane) ||
        !std::isfinite(camera.far_plane)) throw std::runtime_error("Invalid preview camera projection");
    const auto forward = unit(subtract(camera.target, camera.eye));
    const auto right = unit(cross(forward, camera.up));
    return {forward, right, cross(right, forward),
        1 / std::tan(camera.fov_degrees * std::acos(-1.0) / 360), camera.near_plane, camera.far_plane};
}
}

PreviewScene make_preview_scene(const rw::Scene& scene, std::vector<rw::Texture> textures,
                                const PreviewCamera* camera, PreviewLighting lighting) {
    if (!std::isfinite(lighting.ambient) || !std::isfinite(lighting.directional) ||
        !std::isfinite(lighting.fog_density) || lighting.ambient < 0 || lighting.directional < 0 ||
        lighting.fog_density < 0 || lighting.ambient + lighting.directional > 2 ||
        !std::all_of(lighting.fog_color.begin(), lighting.fog_color.end(),
                     [](float value) { return std::isfinite(value) && value >= 0 && value <= 1; }))
        throw std::runtime_error("Invalid preview lighting");
    const auto basis = camera ? camera_basis(*camera) : CameraBasis{};
    const auto light_direction=unit({lighting.light_direction[0],lighting.light_direction[1],lighting.light_direction[2]});
    const auto fold = [](std::string name) {
        for (auto& c : name) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        return name;
    };
    std::map<std::string, std::size_t> names;
    for (std::size_t i = 0; i < textures.size(); ++i) {
        if (!valid_preview_texture(textures[i])) throw std::runtime_error("Invalid preview texture");
        if (!textures[i].name.empty() && !names.emplace(fold(textures[i].name), i).second) {
            throw std::runtime_error("Duplicate TXD texture name");
        }
    }
    const auto fallback = textures.size();
    textures.push_back({"", 1, 1, {255, 255, 255, 255}});
    struct Point { std::array<double, 3> position; std::array<float, 2> uv; };
    std::map<std::size_t, std::vector<Point>> groups;
    std::array<double, 3> lo{}, hi{};
    std::size_t emitted = 0;
    for (const auto& atomic : scene.atomics) {
        const auto& mesh = scene.meshes.at(atomic.mesh);
        const auto& world = scene.frames.at(atomic.frame).world;
        for (const auto& triangle : mesh.triangles) {
            std::size_t texture = fallback;
            if (mesh.materials.empty()) {
                if (fallback != 0) texture = 0;  // Geometry-only fixture.
            } else {
                const auto& name = mesh.materials.at(triangle.material).texture;
                if (!name.empty()) {
                    const auto it = names.find(fold(name));
                    if (it == names.end()) throw std::runtime_error("Missing TXD texture: " + name);
                    texture = it->second;
                }
            }
            for (auto index : triangle.indices) {
                if (emitted >= 3000000) throw std::runtime_error("Preview vertex budget exceeded");
                const auto& vertex = mesh.vertices.at(index);
                const auto& p = vertex.position;
                const auto point = rw::transform_point(world, {p[0], p[1], p[2]});
                if (!emitted++) lo = hi = point;
                for (unsigned axis = 0; axis < 3; ++axis) {
                    lo[axis] = std::min(lo[axis], point[axis]);
                    hi[axis] = std::max(hi[axis], point[axis]);
                }
                groups[texture].push_back({point, vertex.uv});
            }
        }
    }
    std::array<unsigned, 3> axes{0, 1, 2};
    std::stable_sort(axes.begin(), axes.end(), [&](unsigned a, unsigned b) {
        return hi[a] - lo[a] > hi[b] - lo[b];
    });
    const auto x = std::min(axes[0], axes[1]), y = std::max(axes[0], axes[1]);
    const auto span = std::max(hi[x] - lo[x], hi[y] - lo[y]);
    if (!emitted || !std::isfinite(span) || span <= 0) throw std::runtime_error("Invalid preview scene");
    const auto z = axes[2];
    const auto near = basis.near, far = basis.far;
    PreviewScene preview{std::move(textures), {}, lighting};
    for (const auto& [texture, points] : groups) {
        PreviewBatch batch{texture, {}};
        batch.vertices.reserve(points.size() * preview_vertex_floats);
        for (std::size_t i = 0; i < points.size(); i += 3) {
            std::array<std::array<double, 3>, 3> normalized{};
            for (unsigned v = 0; v < 3; ++v) {
                const auto& position = points[i + v].position;
                for (unsigned axis = 0; axis < 3; ++axis) {
                    normalized[v][axis] = (position[axis] - lo[axis]) / span;
                }
            }
            std::array<double, 3> a{}, b{};
            for (unsigned axis = 0; axis < 3; ++axis) {
                a[axis] = normalized[1][axis] - normalized[0][axis];
                b[axis] = normalized[2][axis] - normalized[0][axis];
            }
            const std::array<double, 3> normal{
                a[1]*b[2] - a[2]*b[1], a[2]*b[0] - a[0]*b[2], a[0]*b[1] - a[1]*b[0]};
            const auto length = std::hypot(normal[0], normal[1], normal[2]);
            const auto facing = camera ? dot(normal, light_direction) : normal[z];
            const auto light = std::clamp(static_cast<float>(length > 0 ?
                lighting.ambient + lighting.directional*std::abs(facing)/length : lighting.ambient), 0.0f, 1.0f);
            for (unsigned v = 0; v < 3; ++v) {
                const auto& point = normalized[v];
                const auto relative = camera ? subtract(points[i + v].position, camera->eye) : Vec{};
                const auto distance = camera ? dot(relative, basis.forward) :
                    1.25 + (hi[z] - lo[z]) / span - point[z];
                const auto px = camera ? dot(relative, basis.right) * basis.focal :
                    (point[x] - (hi[x] - lo[x]) / span / 2) * 2;
                const auto py = camera ? dot(relative, basis.up) * basis.focal :
                    (point[y] - (hi[y] - lo[y]) / span / 2) * 2;
                const auto pz = ((far + near)*distance - 2*far*near) / (far - near);
                const auto& uv = points[i + v].uv;
                for (auto value : {px, py, pz, distance}) {
                    if (!(std::abs(value) <= std::numeric_limits<float>::max())) {
                        throw std::runtime_error("Preview projection overflow");
                    }
                    batch.vertices.push_back(static_cast<float>(value));
                }
                batch.vertices.insert(batch.vertices.end(), {uv[0], uv[1], light, 0});
            }
        }
        preview.batches.push_back(std::move(batch));
    }
    return preview;
}

std::vector<float> project_water_surface(const std::vector<float>& water, const PreviewCamera& camera, PreviewLighting lighting) {
    if (water.empty()) return {};
    if (water.size()%15 || water.size()>512*6*5) throw std::runtime_error("Invalid water triangle stream");
    const auto basis=camera_basis(camera);
    std::vector<float> result;
    result.reserve(water.size()/5*preview_vertex_floats);
    for(std::size_t i=0;i<water.size();i+=5) {
        Vec point{water[i],water[i+1],water[i+2]};
        // The flow data affects only a small local wave, not map position.
        point[2]+=0.08*std::sin(lighting.water_phase+point[0]*0.035*water[i+3]+point[1]*0.035*water[i+4]);
        const auto relative=subtract(point,camera.eye);
        const auto depth=dot(relative,basis.forward);
        const auto z=((basis.far+basis.near)*depth-2*basis.far*basis.near)/(basis.far-basis.near);
        for(auto value:{dot(relative,basis.right)*basis.focal,dot(relative,basis.up)*basis.focal,z,depth}) {
            if(!(std::abs(value)<=std::numeric_limits<float>::max()))throw std::runtime_error("Invalid water projection");
            result.push_back(static_cast<float>(value));
        }
        result.insert(result.end(),{0,0,1,0});
    }
    return result;
}

std::vector<float> fit_preview_batch(const PreviewBatch& batch, double aspect) {
    if (!std::isfinite(aspect) || aspect <= 0) throw std::runtime_error("Invalid preview viewport");
    auto result = batch.vertices;
    for (std::size_t i = 0; i < result.size(); i += preview_vertex_floats) {
        result[i] /= std::max(1.0, aspect);
        result[i + 1] *= std::min(1.0, aspect);
    }
    return result;
}
}
