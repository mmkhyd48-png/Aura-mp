#include "aura/collision.hpp"
#include "ColBounds.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace aura {
bool GroundCollision::append(rw::Bytes col, const WorldObject& object) {
    if (!col.data || !col.size || col.size > 32 * 1024 * 1024) {
        throw std::runtime_error("Invalid COL buffer size");
    }
    std::size_t offset = 0;
    std::unordered_map<std::string, sa::ColModel> models;
    auto key = object.model;
    for (auto& c : key) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    while (offset < col.size) {
        const auto* record = col.data + offset;
        if (col.size - offset < 72) throw std::runtime_error("Truncated COL record");
        std::uint32_t size = 0;
        for (unsigned i = 0; i < 4; ++i) size |= std::uint32_t(record[4+i]) << (8*i);
        if (size < 64 || size > col.size - offset - 8) throw std::runtime_error("Invalid COL record length");
        if (std::memcmp(record, "COLL", 4) && std::memcmp(record, "COL2", 4) &&
            std::memcmp(record, "COL3", 4) && std::memcmp(record, "COL4", 4)) {
            throw std::runtime_error("Unknown COL record");
        }
        std::string name;
        for (unsigned i = 8; i < 30 && record[i]; ++i) {
            const auto c = record[i];
            name += static_cast<char>(c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c);
        }
        if (name == key) {
            if (!models.empty()) throw std::runtime_error("Duplicate COL model");
            if (sa::ParseColModels(record, std::size_t(size) + 8, models) != 1) {
                throw std::runtime_error("Malformed COL model");
            }
        }
        offset += std::size_t(size) + 8;
    }
    const auto found = models.find(key);
    if (found == models.end() || found->second.tris.empty()) return false;

    const auto& model = found->second;
    if (model.tris.size() > 1000000 - faces_.size()) throw std::runtime_error("Collision face budget exceeded");
    std::vector<CollisionFace> placed;
    placed.reserve(model.tris.size());
    for (const auto& triangle : model.tris) {
        CollisionFace face{{}, triangle.material};
        const std::array<unsigned, 3> indices{triangle.a, triangle.b, triangle.c};
        for (unsigned i = 0; i < 3; ++i) {
            const auto vertex = 3 * indices[i];
            if (vertex + 2 >= model.verts.size()) throw std::runtime_error("Invalid COL vertex index");
            face.points[i] = rw::transform_point(object.world,
                {model.verts[vertex], model.verts[vertex + 1], model.verts[vertex + 2]});
        }
        placed.push_back(face);
    }
    faces_.insert(faces_.end(), placed.begin(), placed.end());
    return true;
}

std::optional<GroundHit> GroundCollision::trace(double x, double y, double top, double bottom) const {
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(top) ||
        !std::isfinite(bottom) || bottom > top) throw std::runtime_error("Invalid ground query");
    std::optional<GroundHit> hit;
    for (const auto& face : faces_) {
        const auto& a = face.points[0];
        const auto& b = face.points[1];
        const auto& c = face.points[2];
        const auto ux = b[0]-a[0], uy = b[1]-a[1], uz = b[2]-a[2];
        const auto vx = c[0]-a[0], vy = c[1]-a[1], vz = c[2]-a[2];
        const auto area = ux*vy-uy*vx;
        if (std::abs(area) < 1e-12) continue;
        const auto px = x-a[0], py = y-a[1];
        const auto u = (px*vy-py*vx)/area, v = (ux*py-uy*px)/area;
        if (u < 0 || v < 0 || u+v > 1) continue;
        const auto height = a[2]+u*uz+v*vz;
        if (height > top || height < bottom || (hit && height <= hit->height)) continue;
        std::array<double, 3> normal{uy*vz-uz*vy, uz*vx-ux*vz, area};
        const auto length = std::hypot(normal[0], normal[1], normal[2]);
        if (!std::isfinite(length)) continue;
        for (auto& component : normal) component /= area < 0 ? -length : length;
        hit = GroundHit{height, normal, face.material};
    }
    return hit;
}
void step_walker(WalkerState& state, const GroundCollision& ground,
                 std::array<double, 2> move, bool jump_pressed, double seconds, double speed) {
    if (!std::isfinite(speed) || speed < 0 || speed > 8 ||
        !std::isfinite(seconds) || seconds < 0 || seconds > 0.1 ||
        !std::isfinite(state.vertical_speed) ||
        !std::all_of(state.feet.begin(), state.feet.end(), [](double v){ return std::isfinite(v); }) ||
        !std::all_of(move.begin(), move.end(), [](double v){ return std::isfinite(v) && std::abs(v) <= 1; })) {
        throw std::runtime_error("Invalid walker step");
    }
    if (!seconds) return;
    constexpr double gravity = 9.81, max_step = 0.3;
    const auto magnitude = std::max(1.0, std::hypot(move[0], move[1]));
    const auto steps = static_cast<unsigned>(std::ceil(seconds * 120));
    const auto dt = seconds / steps;
    if (jump_pressed && state.grounded) {
        state.vertical_speed = 4.2;
        state.grounded = false;
    }
    for (unsigned i = 0; i < steps; ++i) {
        auto& feet = state.feet;
        feet[0] += move[0] * speed * dt / magnitude;
        feet[1] += move[1] * speed * dt / magnitude;
        if (state.grounded) {
            const auto floor = ground.trace(feet[0], feet[1], feet[2] + max_step, feet[2] - max_step);
            if (floor && floor->normal[2] >= 0.65) {
                feet[2] = floor->height;
                state.vertical_speed = 0;
                continue;
            }
            state.grounded = false;
        }
        state.vertical_speed -= gravity * dt;
        const auto next = feet[2] + state.vertical_speed * dt;
        if (state.vertical_speed <= 0) {
            const auto floor = ground.trace(feet[0], feet[1], feet[2], next);
            if (floor && floor->normal[2] >= 0.65) {
                feet[2] = floor->height;
                state.vertical_speed = 0;
                state.grounded = true;
                continue;
            }
        }
        feet[2] = next;
    }
}
}
