#pragma once

#include <cstdint>
#include <istream>
#include <map>
#include <string>

namespace aura {

struct ImgEntry {
    std::uint64_t offset;
    std::uint64_t stored_bytes;
    std::uint64_t streaming_bytes;
};

// Indexes a seekable San Andreas IMG v2 archive without reading the payloads.
class ImgArchive {
public:
    static ImgArchive parse(std::istream& input);
    const ImgEntry* find(std::string name) const;
    std::size_t size() const noexcept { return entries_.size(); }

private:
    std::map<std::string, ImgEntry> entries_;
};

}  // namespace aura
