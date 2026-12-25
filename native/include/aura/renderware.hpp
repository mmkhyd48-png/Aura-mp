#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace aura::rw {
struct Bytes {
    const std::uint8_t* data = nullptr;
    std::size_t size = 0;
};

struct Chunk {
    std::uint32_t type = 0;
    std::uint32_t library_id = 0;
    Bytes payload;
};

// Returned payloads borrow the original buffer. Iterate subranges by constructing
// a new reader over a known container's payload, never over the remaining file.
class Chunks {
public:
    explicit Chunks(Bytes bytes) : remaining_(bytes) {}
    bool next(Chunk& chunk);
private:
    Bytes remaining_;
};

struct Vertex {
    std::array<float, 3> position{};
    std::array<float, 3> normal{};
    std::array<float, 2> uv{};
    std::array<std::uint8_t, 4> color{255, 255, 255, 255};
};

struct Triangle {
    std::array<std::uint16_t, 3> indices{};
    std::uint16_t material = 0;
};

struct Material { std::string texture; };

struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<Triangle> triangles;
    std::vector<Material> materials;
    bool has_normals = false;
    bool has_uv = false;
};

struct Texture {
    std::string name;
    std::uint16_t width = 0;
    std::uint16_t height = 0;
    // Unpremultiplied RGBA8, tightly packed in source row order.
    std::vector<std::uint8_t> rgba;
    // Cached decoded-pixel fingerprint; zero for caller-created textures.
    std::uint64_t content_hash = 0;
};

// Column-major 3x4 affine transform. Columns are right, up, forward, position.
using Transform = std::array<std::array<double, 3>, 4>;

struct Frame {
    Transform local;
    Transform world;
    std::int32_t parent;
    std::int32_t bone = -1;
    std::string name; // Optional original RenderWare frame-name plugin.
};

struct Atomic {
    std::uint32_t frame;
    std::uint32_t mesh;
    std::uint32_t flags;
};

struct Scene {
    std::vector<Mesh> meshes;
    std::vector<Frame> frames;
    std::vector<Atomic> atomics;
    std::vector<std::size_t> skin_frames;
};

std::array<double, 3> transform_point(const Transform& transform, const std::array<double, 3>& point);
void resolve_frame_worlds(std::vector<Frame>& frames);
std::vector<Mesh> read_dff(Bytes file);
Scene read_dff_scene(Bytes file);
// Borrowed payload; valid only while file storage remains alive.
Bytes find_dff_skin(Bytes file,std::size_t mesh);
std::vector<Texture> read_txd(Bytes file);
}  // namespace aura::rw
