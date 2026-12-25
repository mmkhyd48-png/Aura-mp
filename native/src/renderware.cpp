#include "aura/renderware.hpp"

#include <cmath>
#include <cstring>
#include <stdexcept>
#include <utility>

namespace aura::rw {
namespace {
constexpr std::size_t asset_limit = 64 * 1024 * 1024;

class Reader {
public:
    explicit Reader(Bytes bytes) : bytes_(bytes) {}
    Bytes take(std::size_t n) {
        if (n > bytes_.size || (n && !bytes_.data)) {
            throw std::runtime_error("RenderWare field exceeds its containing range");
        }
        const Bytes result{bytes_.data, n};
        if (n) bytes_.data += n;
        bytes_.size -= n;
        return result;
    }
    Bytes remaining() const { return bytes_; }
    std::uint32_t number(unsigned n) {
        const auto b = take(n);
        std::uint32_t value = 0;
        for (unsigned i = 0; i < n; ++i) value |= std::uint32_t(b.data[i]) << (i * 8);
        return value;
    }
    float scalar() {
        const auto bits = number(4);
        float result;
        static_assert(sizeof(result) == sizeof(bits));
        std::memcpy(&result, &bits, sizeof(result));
        if (!std::isfinite(result)) throw std::runtime_error("Non-finite mesh coordinate");
        return result;
    }
private:
    Bytes bytes_;
};

Chunk next_type(Chunks& reader, std::uint32_t type) {
    Chunk chunk;
    if (!reader.next(chunk) || chunk.type != type) {
        throw std::runtime_error("Missing expected RenderWare chunk");
    }
    return chunk;
}

Chunk find_type(Bytes bytes, std::uint32_t type) {
    Chunks reader(bytes);
    Chunk chunk, result;
    bool found = false;
    while (reader.next(chunk)) {
        if (chunk.type != type) continue;
        if (found) throw std::runtime_error("Duplicate RenderWare container");
        found = true;
        result = chunk;
    }
    if (!found) throw std::runtime_error("Missing RenderWare container");
    return result;
}

void require_end(Reader& reader) {
    if (reader.remaining().size) throw std::runtime_error("Unexpected trailing RenderWare data");
}

Mesh geometry(const Chunk& structure) {
    const auto id = structure.library_id;
    const auto version = id & 0xffff0000
        ? ((((id >> 14) & 0x3ff00) + 0x30000) | ((id >> 16) & 0x3f))
        : id << 8;
    if (version < 0x34000 || version > 0x37000) {
        throw std::runtime_error("Unsupported DFF geometry version");
    }
    Reader reader(structure.payload);
    const auto flags = reader.number(4);
    if (flags & 0x01000000) throw std::runtime_error("Native DFF geometry is unsupported");
    const auto triangles = reader.number(4);
    const auto vertices = reader.number(4);
    const auto morphs = reader.number(4);
    auto uv_sets = (flags >> 16) & 0xff;
    if (!uv_sets) uv_sets = flags & 0x80 ? 2 : flags & 4 ? 1 : 0;
    if (!vertices || vertices > 65536 || triangles > 1000000 || morphs != 1 || uv_sets > 8) {
        throw std::runtime_error("Unsupported DFF geometry counts");
    }
    const std::size_t prefix = std::size_t(vertices) * ((flags & 8 ? 4 : 0) + uv_sets * 8)
        + std::size_t(triangles) * 8 + 24;
    if (prefix > reader.remaining().size) throw std::runtime_error("Truncated DFF geometry");
    Mesh mesh;
    mesh.vertices.resize(vertices);
    mesh.has_uv = uv_sets != 0;
    if (flags & 8) {
        for (auto& vertex : mesh.vertices) {
            for (auto& channel : vertex.color) channel = reader.number(1);
        }
    }
    for (unsigned set = 0; set < uv_sets; ++set) {
        for (auto& vertex : mesh.vertices) {
            const std::array<float, 2> uv{reader.scalar(), reader.scalar()};
            if (!set) vertex.uv = uv;
        }
    }
    mesh.triangles.reserve(triangles);
    for (std::uint32_t i = 0; i < triangles; ++i) {
        const auto b = reader.number(2);
        const auto a = reader.number(2);
        const auto material = reader.number(2);
        const auto c = reader.number(2);
        if (a >= vertices || b >= vertices || c >= vertices) {
            throw std::runtime_error("DFF triangle index out of range");
        }
        mesh.triangles.push_back({{static_cast<std::uint16_t>(a), static_cast<std::uint16_t>(b),
                                   static_cast<std::uint16_t>(c)}, static_cast<std::uint16_t>(material)});
    }
    reader.take(16);  // Morph target bounding sphere.
    const auto positions = reader.number(4);
    const auto normals = reader.number(4);
    if (positions != 1 || normals > 1) throw std::runtime_error("Invalid DFF morph target flags");
    mesh.has_normals = normals == 1;
    for (auto& vertex : mesh.vertices) for (auto& x : vertex.position) x = reader.scalar();
    if (mesh.has_normals) {
        for (auto& vertex : mesh.vertices) for (auto& x : vertex.normal) x = reader.scalar();
    }
    require_end(reader);
    return mesh;
}

constexpr std::uint32_t dxt1 = 0x31545844;
constexpr std::uint32_t dxt5 = 0x35545844;
constexpr std::size_t texture_budget = 128 * 1024 * 1024;

std::array<unsigned, 3> rgb565(const std::uint8_t* p) {
    const unsigned word = p[0] | (unsigned(p[1]) << 8);
    const unsigned r = (word >> 11) & 31, g = (word >> 5) & 63, b = word & 31;
    return {(r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2)};
}

void decode_blocks(Bytes pixels, Texture& out, bool bc3) {
    const auto* block = pixels.data;
    for (unsigned y = 0; y < out.height; y += 4) {
        for (unsigned x = 0; x < out.width; x += 4, block += bc3 ? 16 : 8) {
            const auto* color = block + (bc3 ? 8 : 0);
            const bool four = bc3 || (color[0] | (unsigned(color[1]) << 8)) >
                (color[2] | (unsigned(color[3]) << 8));
            std::array<std::array<unsigned, 3>, 4> palette{rgb565(color), rgb565(color + 2), {}, {}};
            for (unsigned c = 0; c < 3; ++c) {
                const auto a = palette[0][c], b = palette[1][c];
                palette[2][c] = four ? (2 * a + b) / 3 : (a + b) / 2;
                palette[3][c] = four ? (a + 2 * b) / 3 : 0;
            }
            std::array<unsigned, 8> alpha{};
            std::uint64_t alpha_bits = 0;
            if (bc3) {
                alpha[0] = block[0];
                alpha[1] = block[1];
                if (alpha[0] > alpha[1]) {
                    for (unsigned i = 1; i <= 6; ++i) alpha[i + 1] = ((7 - i) * alpha[0] + i * alpha[1]) / 7;
                } else {
                    for (unsigned i = 1; i <= 4; ++i) alpha[i + 1] = ((5 - i) * alpha[0] + i * alpha[1]) / 5;
                    alpha[7] = 255;
                }
                for (unsigned i = 0; i < 6; ++i) alpha_bits |= std::uint64_t(block[i + 2]) << (8 * i);
            }
            for (unsigned i = 0; i < 16; ++i) {
                const auto px = x + i % 4, py = y + i / 4;
                if (px >= out.width || py >= out.height) continue;
                const auto index = (color[4 + i / 4] >> ((i % 4) * 2)) & 3;
                const auto offset = (std::size_t(py) * out.width + px) * 4;
                for (unsigned c = 0; c < 3; ++c) out.rgba[offset + c] = palette[index][c];
                out.rgba[offset + 3] = bc3 ? alpha[(alpha_bits >> (i * 3)) & 7] :
                    !four && index == 3 ? 0 : 255;
            }
        }
    }
}

Texture texture(Bytes bytes, std::size_t& remaining_budget) {
    Reader reader(bytes);
    if (reader.number(4) != 9) throw std::runtime_error("Only D3D9 native TXD textures are supported");
    reader.take(4);  // Filter and address flags.
    const auto name = reader.take(32);
    reader.take(32);  // Mask name.
    const auto raster = reader.number(4);
    const auto format = reader.number(4);
    const auto width = reader.number(2);
    const auto height = reader.number(2);
    const auto depth = reader.number(1);
    const auto levels = reader.number(1);
    const auto type = reader.number(1);
    const auto flags = reader.number(1);
    const bool compressed = format == dxt1 || format == dxt5;
    if (!width || !height || width > 4096 || height > 4096 || !levels || levels > 13 ||
        type != 4 || (flags & 2) || (raster & 0x6000) ||
        (compressed ? !(flags & 8) : depth != 32 || (flags & 0x0c) ||
            (format != 21 && format != 22))) {
        throw std::runtime_error("Unsupported TXD raster layout");
    }
    const auto decoded_size = std::size_t(width) * height * 4;
    if (decoded_size > remaining_budget) throw std::runtime_error("TXD decoded size exceeds import limit");
    remaining_budget -= decoded_size;
    Texture result;
    for (std::size_t i = 0; i < name.size && name.data[i]; ++i) {
        result.name += static_cast<char>(name.data[i]);
    }
    result.width = width;
    result.height = height;
    auto w = width, h = height;
    for (std::uint32_t level = 0; level < levels; ++level) {
        const auto expected = compressed
            ? std::size_t((w + 3) / 4) * ((h + 3) / 4) * (format == dxt1 ? 8 : 16)
            : std::size_t(w) * h * 4;
        if (reader.number(4) != expected) throw std::runtime_error("Invalid TXD mip size");
        const auto pixels = reader.take(expected);
        if (!level) {
            result.rgba.resize(decoded_size);
            if (compressed) decode_blocks(pixels, result, format == dxt5);
            else for (std::size_t i = 0; i < expected; i += 4) {
                result.rgba[i] = pixels.data[i + 2];
                result.rgba[i + 1] = pixels.data[i + 1];
                result.rgba[i + 2] = pixels.data[i];
                result.rgba[i + 3] = format == 21 ? pixels.data[i + 3] : 255;
            }
        }
        w = w > 1 ? w / 2 : 1;
        h = h > 1 ? h / 2 : 1;
    }
    require_end(reader);
    // Compute once during decode, not on every world submission. Consumers
    // still compare the actual pixels when a fingerprint matches.
    std::uint64_t hash = 14695981039346656037ull;
    for (const auto byte : result.rgba) { hash ^= byte; hash *= 1099511628211ull; }
    result.content_hash = hash ? hash : 1;
    return result;
}
}  // namespace

bool Chunks::next(Chunk& chunk) {
    if (!remaining_.size) return false;
    Reader reader(remaining_);
    const auto type = reader.number(4);
    const auto length = reader.number(4);
    const auto library_id = reader.number(4);
    const auto payload = reader.take(length);
    chunk = {type, library_id, payload};
    remaining_ = reader.remaining();
    return true;
}

namespace {
Chunk dff_clump(Bytes file) {
    if (file.size > asset_limit) throw std::runtime_error("DFF exceeds import limit");
    return find_type(file, 0x10);
}

std::vector<Material> read_materials(Bytes payload) {
    Chunks children(payload);
    Chunk node;
    bool found = false;
    Chunk list;
    while (children.next(node)) {
        if (node.type != 8) continue;
        if (found) throw std::runtime_error("Duplicate DFF material list");
        found = true;
        list = node;
    }
    if (!found) return {};
    Chunks entries(list.payload);
    Reader indices(next_type(entries, 1).payload);
    const auto count = indices.number(4);
    if (count > 65536 || indices.remaining().size != std::size_t(count) * 4) {
        throw std::runtime_error("Invalid DFF material count");
    }
    std::vector<Material> result;
    result.reserve(count);
    for (unsigned i = 0; i < count; ++i) {
        const auto reuse = indices.number(4);
        if (reuse != 0xffffffff) {
            if (reuse >= i) throw std::runtime_error("Invalid DFF material reference");
            result.push_back(result[reuse]);
            continue;
        }
        const auto item = next_type(entries, 7);
        Reader header(find_type(item.payload, 1).payload);
        header.take(12);
        const auto textured = header.number(4);
        Material material;
        if (textured) {
            Chunks texture(find_type(item.payload, 6).payload);
            next_type(texture, 1);
            const auto name = next_type(texture, 2).payload;
            if (name.size > 256) throw std::runtime_error("Invalid DFF texture name");
            for (std::size_t n = 0; n < name.size && name.data[n]; ++n) {
                material.texture += static_cast<char>(name.data[n]);
            }
            if (material.texture.empty()) throw std::runtime_error("Empty DFF texture name");
        }
        result.push_back(std::move(material));
    }
    if (entries.next(node)) throw std::runtime_error("Unexpected DFF material list member");
    return result;
}

std::vector<Mesh> read_meshes(Bytes clump) {
    const auto geometry_list = find_type(clump, 0x1a);
    Chunks children(geometry_list.payload);
    Reader count(next_type(children, 1).payload);
    const auto total = count.number(4);
    require_end(count);
    if (!total || total > 256) throw std::runtime_error("Unsupported DFF geometry count");
    std::vector<Mesh> meshes;
    meshes.reserve(total);
    for (std::uint32_t i = 0; i < total; ++i) {
        const auto entry = next_type(children, 0x0f);
        auto mesh = geometry(find_type(entry.payload, 1));
        mesh.materials = read_materials(entry.payload);
        for (const auto& triangle : mesh.triangles) {
            if (!mesh.materials.empty() && triangle.material >= mesh.materials.size()) {
                throw std::runtime_error("Invalid DFF triangle material");
            }
        }
        meshes.push_back(std::move(mesh));
    }
    Chunk extra;
    if (children.next(extra)) throw std::runtime_error("Unexpected DFF geometry list member");
    return meshes;
}

Transform compose(Transform parent, Transform local) {
    local[3] = transform_point(parent, local[3]);
    parent[3] = {};
    for (unsigned col = 0; col < 3; ++col) {
        local[col] = transform_point(parent, local[col]);
    }
    return local;
}
}  // namespace

std::array<double, 3> transform_point(const Transform& transform, const std::array<double, 3>& point) {
    auto result = transform[3];
    for (unsigned row = 0; row < 3; ++row) {
        for (unsigned col = 0; col < 3; ++col) result[row] += transform[col][row] * point[col];
        if (!std::isfinite(result[row])) throw std::runtime_error("DFF transform overflow");
    }
    return result;
}

void resolve_frame_worlds(std::vector<Frame>& frames) {
    const auto count = frames.size();
    if (count > 65536) throw std::runtime_error("DFF frame count exceeds limit");
    for (const auto& frame : frames) {
        if (frame.parent < -1 || (frame.parent >= 0 && std::size_t(frame.parent) >= count)) {
            throw std::runtime_error("Invalid DFF frame parent");
        }
    }
    // Resolve parents before children without recursion or requiring file order.
    std::vector<std::uint8_t> visited(count);
    std::vector<std::uint32_t> path;
    for (std::uint32_t i = 0; i < count; ++i) {
        auto index = static_cast<std::int32_t>(i);
        while (index >= 0 && visited[index] != 2) {
            if (visited[index] == 1) throw std::runtime_error("Cyclic DFF frame hierarchy");
            visited[index] = 1;
            path.push_back(static_cast<std::uint32_t>(index));
            index = frames[index].parent;
        }
        while (!path.empty()) {
            const auto member = path.back();
            path.pop_back();
            auto& frame = frames[member];
            frame.world = frame.parent < 0 ? frame.local : compose(frames[frame.parent].world, frame.local);
            visited[member] = 2;
        }
    }

}

std::vector<Mesh> read_dff(Bytes file) {
    return read_meshes(dff_clump(file).payload);
}

Bytes find_dff_skin(Bytes file,std::size_t mesh) {
    const auto list=find_type(dff_clump(file).payload,0x1a);
    Chunks children(list.payload);
    Reader count(next_type(children,1).payload);
    const auto total=count.number(4);
    if(total>256||mesh>=total)throw std::runtime_error("Invalid skin mesh index");
    Chunk entry;
    for(std::size_t i=0;i<=mesh;++i)entry=next_type(children,0x0f);
    Chunks members(entry.payload);
    Chunk member,plugin;
    Bytes result{};
    while(members.next(member)) {
        if(member.type!=3)continue;
        Chunks plugins(member.payload);
        while(plugins.next(plugin))if(plugin.type==0x116) {
            if(result.data)throw std::runtime_error("Duplicate skin plugin");
            result=plugin.payload;
        }
    }
    if(!result.data)throw std::runtime_error("Missing DFF skin plugin");
    return result;
}

Scene read_dff_scene(Bytes file) {
    const auto clump = dff_clump(file);
    Chunks top(clump.payload);
    Chunk first;
    if (top.next(first) && first.type == 0x1a && !top.next(first)) {
        // Preserve the original geometry-only synthetic fixture.
        Scene scene;
        scene.meshes = read_meshes(clump.payload);
        const Transform identity{{{1,0,0}, {0,1,0}, {0,0,1}, {0,0,0}}};
        scene.frames.push_back({identity, identity, -1});
        for (std::uint32_t i = 0; i < scene.meshes.size(); ++i) scene.atomics.push_back({0, i, 0});
        return scene;
    }
    Reader header(find_type(clump.payload, 1).payload);
    const auto atomic_count = header.number(4);
    if (header.remaining().size == 8) header.take(8);  // Light and camera counts.
    require_end(header);
    if (atomic_count > 65536) throw std::runtime_error("DFF atomic count exceeds limit");

    Scene scene;
    const auto frame_list = find_type(clump.payload, 0x0e);
    Reader data(find_type(frame_list.payload, 1).payload);
    const auto count = data.number(4);
    if (count > 65536 || data.remaining().size != std::size_t(count) * 56) {
        throw std::runtime_error("Invalid DFF frame list size");
    }
    scene.frames.resize(count);
    for (auto& frame : scene.frames) {
        for (auto& col : frame.local) for (auto& value : col) value = data.scalar();
        const auto parent = data.number(4);
        if (parent != 0xffffffff && parent >= count) throw std::runtime_error("Invalid DFF frame parent");
        frame.parent = parent == 0xffffffff ? -1 : static_cast<std::int32_t>(parent);
        data.take(4);  // RenderWare frame flags.
    }

    std::vector<std::uint32_t> palette_ids;
    Chunks extensions(frame_list.payload);
    next_type(extensions, 1);
    Chunk extension;
    for (auto& frame : scene.frames) {
        if (!extensions.next(extension)) break;  // Older geometry fixtures omit extensions.
        if (extension.type != 3) throw std::runtime_error("Invalid frame extension");
        Chunks plugins(extension.payload);
        Chunk plugin;
        bool hanim = false, frame_name_seen=false;
        while (plugins.next(plugin)) {
            if(plugin.type==39056126u) {
                if(plugin.payload.size>128||frame_name_seen)throw std::runtime_error("Invalid frame-name plugin");
                frame_name_seen=true;
                if(plugin.payload.size) {
                    const char* text=reinterpret_cast<const char*>(plugin.payload.data);
                    std::size_t length=0;while(length<plugin.payload.size&&text[length])++length;
                    frame.name.assign(text,length);
                }
                continue;
            }
            if (plugin.type != 0x11e) continue;
            if (hanim) throw std::runtime_error("Duplicate HAnim frame plugin");
            hanim = true;
            Reader record(plugin.payload);
            record.take(4);  // Version.
            const auto id = record.number(4);
            if (id != 0xffffffff && id > 0x7fffffff) throw std::runtime_error("Invalid HAnim bone ID");
            frame.bone = id == 0xffffffff ? -1 : static_cast<std::int32_t>(id);
            const auto nodes = record.number(4);
            if (nodes) record.take(8);  // Hierarchy flags and keyframe size.
            if (nodes > 65536) throw std::runtime_error("HAnim node count exceeds limit");
            if(nodes) {
                if(!palette_ids.empty())throw std::runtime_error("Multiple HAnim hierarchies unsupported");
                palette_ids.assign(nodes,0xffffffff);
                for(std::uint32_t n=0;n<nodes;++n){
                    const auto bone=record.number(4),index=record.number(4);
                    record.take(4);
                    if(bone>0x7fffffff||index>=nodes||palette_ids[index]!=0xffffffff)
                        throw std::runtime_error("Invalid HAnim palette");
                    palette_ids[index]=bone;
                }
            }
            require_end(record);
        }
    }
    if (extensions.next(extension)) throw std::runtime_error("Excess DFF frame extensions");
    for(auto id:palette_ids){
        std::size_t found=scene.frames.size();
        for(std::size_t i=0;i<scene.frames.size();++i)
            if(scene.frames[i].bone==static_cast<std::int32_t>(id)){
                if(found!=scene.frames.size())throw std::runtime_error("Ambiguous HAnim bone");
                found=i;
            }
        if(found==scene.frames.size())throw std::runtime_error("Missing HAnim bone");
        scene.skin_frames.push_back(found);
    }
    resolve_frame_worlds(scene.frames);

    scene.meshes = read_meshes(clump.payload);
    Chunks children(clump.payload);
    Chunk child;
    while (children.next(child)) {
        if (child.type != 0x14) continue;
        if (scene.atomics.size() == atomic_count) throw std::runtime_error("Unexpected DFF atomic");
        Reader atomic(find_type(child.payload, 1).payload);
        const Atomic entry{atomic.number(4), atomic.number(4), atomic.number(4)};
        atomic.take(4);  // Reserved.
        require_end(atomic);
        if (entry.frame >= count || entry.mesh >= scene.meshes.size()) {
            throw std::runtime_error("Invalid DFF atomic reference");
        }
        scene.atomics.push_back(entry);
    }
    if (scene.atomics.size() != atomic_count) throw std::runtime_error("Missing DFF atomic");
    return scene;
}

std::vector<Texture> read_txd(Bytes file) {
    if (file.size > asset_limit) throw std::runtime_error("TXD exceeds import limit");
    const auto dict = find_type(file, 0x16);
    Chunks children(dict.payload);
    Reader header(next_type(children, 1).payload);
    const auto count = header.number(2);
    header.take(2);  // Device identifier.
    require_end(header);
    if (count > 4096) throw std::runtime_error("TXD texture count exceeds import limit");
    std::vector<Texture> textures;
    textures.reserve(count);
    auto remaining_budget = texture_budget;
    for (std::uint32_t i = 0; i < count; ++i) {
        const auto entry = next_type(children, 0x15);
        textures.push_back(texture(find_type(entry.payload, 1).payload, remaining_budget));
    }
    Chunk extension;
    while (children.next(extension)) {
        if (extension.type != 3) throw std::runtime_error("Unexpected TXD dictionary member");
    }
    return textures;
}
}  // namespace aura::rw
