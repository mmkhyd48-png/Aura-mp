#pragma once
#include "aura/gameplay_world.hpp"
#include <fstream>

namespace aura {
// Owns the archive backing the gameplay session. Explicit COL files are
// supplied by the host; automatic archive discovery is not implemented.
class GameplayFiles {
public:
    GameplayFiles(const std::string& ide, const std::string& ipl,
                  const std::string& img, const std::vector<std::string>& cols,
                  std::array<double,3> spawn, unsigned interior,
                  GameplayWorldLimits limits = {})
        : stream_(img, std::ios::binary), index_(ImgArchive::parse(stream_)) {
        if (cols.empty() || cols.size()>32 || interior>255 ||
            !std::all_of(spawn.begin(),spawn.end(),[](double v){return std::isfinite(v);}))
            throw std::runtime_error("Invalid gameplay spawn or collision inputs");
        const auto definitions=read(ide,16*1024*1024);
        const auto placements=read(ipl,16*1024*1024);
        auto doc=read_world_document(
            std::string_view(reinterpret_cast<const char*>(definitions.data()),definitions.size()),
            {placements.data(),placements.size()});
        if (placements.size()>=4 && std::string_view(
            reinterpret_cast<const char*>(placements.data()),4)=="bnry") {
            for(auto& object:doc.objects) object.lod=-1;
        } else {
            doc.objects=assemble_world_sections(std::move(doc.objects),{});
        }
        GroundCollision ground;
        // Load collision for the selected section, independent of visual LOD.
        for(const auto& path:cols) {
            const auto bytes=read(path,32*1024*1024);
            for(const auto& object:doc.objects) {
                if(object.interior==interior)
                    ground.append({bytes.data(),bytes.size()},object);
            }
        }
        const auto hit=ground.trace(spawn[0],spawn[1],spawn[2]+2,spawn[2]-10);
        if(!hit || hit->normal[2]<0.65)
            throw std::runtime_error("No walkable collision near gameplay spawn");
        spawn[2]=hit->height;
        world_=std::make_unique<GameplayWorld>(std::move(doc.objects),
            std::vector<WorldArchiveSource>{{stream_,index_}},
            std::move(doc.texture_parents),std::move(ground),
            WalkerState{spawn,0,true},interior,limits);
    }
    GameplayFiles(const GameplayFiles&)=delete;
    GameplayFiles& operator=(const GameplayFiles&)=delete;
    GameplayFiles(GameplayFiles&&)=delete;
    GameplayFiles& operator=(GameplayFiles&&)=delete;
    GameplayWorld& world() {return *world_;}
    const GameplayWorld& world() const {return *world_;}
private:
    static std::vector<std::uint8_t> read(const std::string& path,std::size_t cap) {
        std::ifstream file(path,std::ios::binary|std::ios::ate);
        const auto length=file.tellg();
        if(length<=0 || length>static_cast<std::streamoff>(cap))
            throw std::runtime_error("Invalid gameplay asset size");
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length));
        file.seekg(0);
        if(!file.read(reinterpret_cast<char*>(bytes.data()),length) ||
           file.peek()!=std::char_traits<char>::eof())
            throw std::runtime_error("Gameplay asset changed while reading");
        return bytes;
    }
    std::ifstream stream_;
    ImgArchive index_;
    std::unique_ptr<GameplayWorld> world_;
};
}
