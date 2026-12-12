#include "aura/img_archive.hpp"

#include <array>
#include <stdexcept>

namespace aura {
namespace {
constexpr std::uint64_t sector_bytes = 2048;
constexpr std::uint64_t record_bytes = 32;
constexpr std::uint32_t max_entries = 262144;

std::uint32_t little_endian(const unsigned char* bytes, unsigned count) {
    std::uint32_t result = 0;
    for (unsigned i = 0; i < count; ++i) {
        result |= std::uint32_t(bytes[i]) << (8 * i);
    }
    return result;
}

template <std::size_t N>
void read(std::istream& input, std::array<unsigned char, N>& data) {
    if (!input.read(reinterpret_cast<char*>(data.data()), N)) {
        throw std::runtime_error("Truncated IMG directory");
    }
}

std::string folded(std::string name) {
    for (char& ch : name) {
        if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
    }
    return name;
}
}  // namespace

ImgArchive ImgArchive::parse(std::istream& input) {
    input.seekg(0, std::ios::end);
    const auto end = input.tellg();
    if (end < 8) throw std::runtime_error("Missing IMG header");
    const auto file_size = static_cast<std::uint64_t>(end);
    input.seekg(0);

    std::array<unsigned char, 8> header{};
    read(input, header);
    if (std::string(header.begin(), header.begin() + 4) != "VER2") {
        throw std::runtime_error("Unsupported IMG version");
    }
    const auto count = little_endian(header.data() + 4, 4);
    const auto directory_end = header.size() + count * record_bytes;
    if (count > max_entries || directory_end > file_size) {
        throw std::runtime_error("Invalid IMG directory size");
    }

    ImgArchive archive;
    for (std::uint32_t i = 0; i < count; ++i) {
        std::array<unsigned char, record_bytes> record{};
        read(input, record);
        const auto offset = little_endian(record.data(), 4) * sector_bytes;
        const auto streaming = little_endian(record.data() + 4, 2) * sector_bytes;
        const auto stored_field = little_endian(record.data() + 6, 2) * sector_bytes;
        const auto stored = stored_field ? stored_field : streaming;
        if (offset < directory_end || offset > file_size ||
            stored == 0 || stored > file_size - offset) {
            throw std::runtime_error("IMG entry lies outside the payload");
        }
        std::string name;
        for (std::size_t j = 8; j < record.size() && record[j] != 0; ++j) {
            const auto ch = record[j];
            if (ch < 32 || ch == 127 || ch == '/' || ch == '\\' || ch == ':') {
                throw std::runtime_error("Invalid IMG entry name");
            }
            name += static_cast<char>(ch);
        }
        if (name.empty() || name == "." || name == "..") {
            throw std::runtime_error("Invalid IMG entry name");
        }
        if (!archive.entries_.emplace(folded(name), ImgEntry{offset, stored, streaming ? streaming : stored}).second) {
            throw std::runtime_error("Duplicate IMG entry name");
        }
    }
    return archive;
}

const ImgEntry* ImgArchive::find(std::string name) const {
    const auto it = entries_.find(folded(name));
    return it == entries_.end() ? nullptr : &it->second;
}
}  // namespace aura
