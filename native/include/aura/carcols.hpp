#pragma once
#include <array>
#include <cstdint>
#include <istream>
#include <sstream>
#include <string>
#include <unordered_map>

namespace aura {
class Carcols {
public:
    bool load(std::istream& input, std::size_t max_lines = 4096) {
        colours_.clear(); std::string line; std::size_t lines=0;
        while (lines++ < max_lines && std::getline(input,line)) {
            if (line.empty() || line[0]=='#' || line[0]=='/') continue;
            for (char& c : line) if (c==',') c=' ';
            unsigned id=0,r=0,g=0,b=0; char extra=0;
            std::istringstream ss(line);
            if (!(ss>>id>>r>>g>>b) || (ss>>extra) || id>255 || r>255 || g>255 || b>255) continue;
            colours_[static_cast<std::uint8_t>(id)] = {static_cast<std::uint8_t>(r),static_cast<std::uint8_t>(g),static_cast<std::uint8_t>(b),255};
        }
        return !colours_.empty();
    }
    std::array<std::uint8_t,4> colour(std::uint8_t id) const { auto it=colours_.find(id); return it==colours_.end()?std::array<std::uint8_t,4>{255,255,255,255}:it->second; }
    std::size_t size() const noexcept { return colours_.size(); }
private:
    std::unordered_map<std::uint8_t,std::array<std::uint8_t,4>> colours_;
};
}
