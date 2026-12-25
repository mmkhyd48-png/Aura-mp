#include "aura/gameplay_files.hpp"
#include <filesystem>
#include <iostream>
#include <set>

int main(int argc,char**argv) {
    if(argc!=3) return 2;
    namespace fs=std::filesystem;
    const fs::path stock=argv[1],bank=argv[2];
    std::set<unsigned> seen;
    unsigned passed=0;
    std::size_t total=0;
    const aura::PreviewCamera camera{{0,-4,1.4},{0,0,1},{0,0,1}};
    for(const auto& file:fs::directory_iterator(stock)){
        if(!file.is_regular_file()||file.path().extension()!=".dff")continue;
        const auto stem=file.path().stem().string();
        if(stem.empty()||stem.size()>3||stem.find_first_not_of("0123456789")!=std::string::npos)continue;
        const auto id=static_cast<unsigned>(std::stoul(stem));
        if(id>311||!seen.insert(id).second)continue;
        try {
            auto asset=aura::GameplayFiles::read_animated_asset(file.path().string(),
                (stock/(stem+".txd")).string(),bank.string(),{});
            std::size_t triangles=0;
            for(const auto pose:{aura::Locomotion::idle,aura::Locomotion::walk,aura::Locomotion::sprint}){
                auto mesh=asset.first.sample_state(pose,0.2);
                const auto preview=aura::pedestrian_preview(mesh,asset.second,{0,0,0},0,camera);
                std::size_t count=0;
                for(const auto& batch:preview.batches)count+=batch.vertices.size()/(3*aura::preview_vertex_floats);
                if(!count)throw std::runtime_error("empty preview");
                triangles+=count;
            }
            ++passed;total+=triangles;
        }catch(const std::exception& e){std::cout<<"Unavailable "<<id<<": "<<e.what()<<"\n";}
    }
    std::cout<<"Original stock ped idle/walk/sprint previews "<<passed<<"/"<<seen.size()
             <<", total triangles "<<total<<"\n";
    return !seen.empty() && passed==seen.size()?0:1;
}
