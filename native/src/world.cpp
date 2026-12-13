#include "aura/world.hpp"

#include "BinaryIpl.h"
#include "TextData.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace aura {
namespace {
constexpr std::size_t max_asset = 64 * 1024 * 1024;
constexpr std::size_t max_document = 16 * 1024 * 1024;

std::string asset_name(const std::string& name) {
    if (name.empty() || name.size() > 20 || name.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") != std::string::npos) {
        throw std::runtime_error("Invalid IDE asset name");
    }
    return name;
}

WorldObject object_for(const sa::IdeDb& definitions, int id, unsigned interior, int lod,
                       const float* pos, const float* rot) {
    const auto* def = definitions.Find(id);
    if (!def) throw std::runtime_error("IPL references missing static IDE object " + std::to_string(id));
    const auto distance = *std::max_element(def->drawDist, def->drawDist + def->meshCount);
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
    return {id, interior, lod, asset_name(def->model), asset_name(def->txd), distance, world};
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

std::vector<WorldObject> read_world_objects(std::string_view ide, rw::Bytes ipl) {
    if (ide.empty() || ide.size() > max_document || !ipl.data || !ipl.size || ipl.size > max_document) {
        throw std::runtime_error("World document size outside limits");
    }
    sa::IdeDb definitions;
    std::istringstream ide_stream{std::string(ide)};
    if (!definitions.Load(ide_stream) || definitions.Stats().badLines) {
        throw std::runtime_error("Malformed IDE document");
    }

    std::vector<WorldObject> result;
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
            result.push_back(object_for(definitions, row.id, row.interior, row.lod, row.pos, row.rot));
        }
    }
    return result;
}

std::vector<std::size_t> visible_world_objects(const std::vector<WorldObject>& objects,
    std::array<double, 3> eye, unsigned interior, double radius, std::size_t limit) {
    if (!std::isfinite(radius) || radius <= 0 ||
        !std::all_of(eye.begin(), eye.end(), [](double v) { return std::isfinite(v); })) {
        throw std::runtime_error("Invalid world selection range");
    }
    std::vector<std::pair<double, std::size_t>> candidates;
    for (std::size_t i = 0; i < objects.size(); ++i) {
        const auto& item = objects[i];
        if (item.interior != interior) continue;
        const auto& p = item.world[3];
        const auto distance = std::hypot(p[0]-eye[0], p[1]-eye[1], p[2]-eye[2]);
        if (distance <= std::min(radius, item.draw_distance)) candidates.emplace_back(distance, i);
    }
    limit = std::min(candidates.size(), limit);
    std::partial_sort(candidates.begin(), candidates.begin() + limit, candidates.end());
    std::vector<std::size_t> visible;
    for (std::size_t i = 0; i < limit; ++i) visible.push_back(candidates[i].second);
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
}  // namespace aura
