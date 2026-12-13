#include "aura/mesh_preview.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>
#include <utility>

namespace aura {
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
PreviewScene make_preview_scene(const rw::Scene& scene, std::vector<rw::Texture> textures) {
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
    PreviewScene preview{std::move(textures), {}};
    for (const auto& [texture, points] : groups) {
        PreviewBatch batch{texture, {}};
        batch.vertices.reserve(points.size() * 4);
        for (const auto& point : points) {
            for (const auto axis : {x, y}) {
                batch.vertices.push_back(static_cast<float>(
                    ((point.position[axis] - lo[axis]) / span - (hi[axis] - lo[axis]) / span / 2) * 1.8));
            }
            batch.vertices.insert(batch.vertices.end(), point.uv.begin(), point.uv.end());
        }
        preview.batches.push_back(std::move(batch));
    }
    return preview;
}

std::vector<float> fit_preview_batch(const PreviewBatch& batch, double aspect) {
    if (!std::isfinite(aspect) || aspect <= 0) throw std::runtime_error("Invalid preview viewport");
    auto result = batch.vertices;
    for (std::size_t i = 0; i < result.size(); i += 4) {
        result[i] /= std::max(1.0, aspect);
        result[i + 1] *= std::min(1.0, aspect);
    }
    return result;
}
}
