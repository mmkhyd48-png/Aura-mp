#include "aura/mesh_preview.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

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
