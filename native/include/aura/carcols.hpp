#pragma once
#include <array>
#include <cstdint>
#include <istream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace aura {
class Carcols {
public:
    bool load(std::istream& input, std::size_t max_lines = 4096) {
        colours_.clear(); combinations_.clear(); std::string line; std::size_t lines=0; enum class Section { none, colours, cars } section=Section::none;
        while (lines++ < max_lines && std::getline(input,line)) {
            if (line.empty() || line[0]=='#' || line[0]=='/') continue;
            if (line=="col" || line=="colors" || line=="colour") { section=Section::colours; continue; }
            if (line=="car" || line=="cars") { section=Section::cars; continue; }
            for (char& c : line) if (c==',') c=' ';
            unsigned id=0,r=0,g=0,b=0; char extra=0;
            std::istringstream ss(line);
            if (section==Section::cars) {
                std::vector<unsigned> values; unsigned value=0;
                while (ss>>value) values.push_back(value);
                if (values.size() < 3 || values.front() > 611 || values.size() > 33) continue;
                for (std::size_t i=1; i+1<values.size(); i+=2)
                    if (values[i] <= 255 && values[i+1] <= 255)
                        combinations_[values.front()].push_back({static_cast<std::uint8_t>(values[i]), static_cast<std::uint8_t>(values[i+1])});
                continue;
            }
            if (!(ss>>id>>r>>g>>b) || (ss>>extra) || id>255 || r>255 || g>255 || b>255) continue;
            colours_[static_cast<std::uint8_t>(id)] = {static_cast<std::uint8_t>(r),static_cast<std::uint8_t>(g),static_cast<std::uint8_t>(b),255};
        }
        return !colours_.empty();
    }
    std::array<std::uint8_t,4> colour(std::uint8_t id) const { auto it=colours_.find(id); return it==colours_.end()?std::array<std::uint8_t,4>{255,255,255,255}:it->second; }
    std::size_t size() const noexcept { return colours_.size(); }
    std::vector<std::array<std::uint8_t,2>> vehicle_combinations(unsigned model) const { auto it= combinations_.find(model); return it==combinations_.end()?std::vector<std::array<std::uint8_t,2>>{}:it->second; }
private:
    std::unordered_map<std::uint8_t,std::array<std::uint8_t,4>> colours_;
    std::unordered_map<unsigned,std::vector<std::array<std::uint8_t,2>>> combinations_;
};
}
