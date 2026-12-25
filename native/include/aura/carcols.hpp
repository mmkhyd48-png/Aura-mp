#pragma once
#include <array>
#include <algorithm>
#include <cctype>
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
        colours_.clear(); combinations_.clear(); named_combinations_.clear();
        std::string line; std::size_t lines=0; unsigned next_colour=0;
        enum class Section { none, colours, cars, cars4 } section=Section::none;
        while (lines++ < max_lines && std::getline(input,line)) {
            if (line.size()>4096) continue;
            if (const auto comment=line.find('#'); comment!=line.npos) line.resize(comment);
            const auto first=line.find_first_not_of(" \t\r");
            if (first==line.npos || line[first]=='/') continue;
            line=line.substr(first,line.find_last_not_of(" \t\r")-first+1);
            if (line=="col" || line=="colors" || line=="colour") { section=Section::colours; continue; }
            if (line=="car" || line=="cars") { section=Section::cars; continue; }
            if (line=="car4") { section=Section::cars4; continue; }
            if (line=="end") { section=Section::none; continue; }
            for (char& c : line) if (c==',') c=' ';
            std::istringstream ss(line);
            if (section==Section::cars || section==Section::cars4) {
                std::string key; if (!(ss>>key) || key.size()>20) continue;
                std::vector<unsigned> values; unsigned value=0;
                while (ss>>value) values.push_back(value);
                const std::size_t stride=section==Section::cars4?4:2;
                if (!ss.eof() || values.empty() || values.size()>32 || values.size()%stride ||
                    std::any_of(values.begin(),values.end(),[](unsigned v){return v>255;})) continue;
                std::vector<std::array<std::uint8_t,2>> pairs;
                for(std::size_t i=0;i<values.size();i+=stride)
                    pairs.push_back({static_cast<std::uint8_t>(values[i]),static_cast<std::uint8_t>(values[i+1])});
                if(key.find_first_not_of("0123456789")==std::string::npos) {
                    if (key.size()>3) continue;
                    auto id=static_cast<unsigned>(std::stoul(key)); if(id>611)continue;
                    combinations_[id]=std::move(pairs);
                } else if (key.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")==std::string::npos) {
                    std::transform(key.begin(),key.end(),key.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
                    named_combinations_[key]=std::move(pairs);
                }
                continue;
            }
            std::vector<unsigned> values;unsigned value=0;
            while(ss>>value) values.push_back(value);
            if(!ss.eof() || (values.size()!=3 && values.size()!=4) ||
               std::any_of(values.begin(),values.end(),[](unsigned v){return v>255;}))continue;
            const bool implicit=values.size()==3;
            if(implicit && section!=Section::colours)continue;
            unsigned id=implicit?next_colour:values[0], base=implicit?0:1;
            if(id>255)continue;
            colours_[static_cast<std::uint8_t>(id)]={static_cast<std::uint8_t>(values[base]),static_cast<std::uint8_t>(values[base+1]),static_cast<std::uint8_t>(values[base+2]),255};
            next_colour=id+1;
        }
        return !colours_.empty();
    }
    std::array<std::uint8_t,4> colour(std::uint8_t id) const { auto it=colours_.find(id); return it==colours_.end()?std::array<std::uint8_t,4>{255,255,255,255}:it->second; }
    std::size_t size() const noexcept { return colours_.size(); }
    std::vector<std::array<std::uint8_t,2>> vehicle_combinations(unsigned model) const { auto it= combinations_.find(model); return it==combinations_.end()?std::vector<std::array<std::uint8_t,2>>{}:it->second; }
    std::vector<std::array<std::uint8_t,2>> vehicle_combinations(std::string model) const {
        std::transform(model.begin(),model.end(),model.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
        auto it=named_combinations_.find(model); return it==named_combinations_.end()?std::vector<std::array<std::uint8_t,2>>{}:it->second;
    }
private:
    std::unordered_map<std::string,std::vector<std::array<std::uint8_t,2>>> named_combinations_;
    std::unordered_map<std::uint8_t,std::array<std::uint8_t,4>> colours_;
    std::unordered_map<unsigned,std::vector<std::array<std::uint8_t,2>>> combinations_;
};
}
