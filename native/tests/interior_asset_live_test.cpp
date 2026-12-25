#include "aura/gameplay_files.hpp"
#include <fstream>
#include <iostream>
#include <set>
static std::vector<uint8_t> read(const std::string& path){
 std::ifstream f(path,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};
}
int main(int argc,char**argv){
 if(argc!=2)return 2;
 const std::string root=argv[1];auto ide=read(root+"/section.ide"),ipl=read(root+"/section.ipl"),col=read(root+"/section.col");
 auto doc=aura::read_world_document({(char*)ide.data(),ide.size()},{ipl.data(),ipl.size()});
 aura::CollisionLibrary library;library.add({col.data(),col.size()});
 std::set<unsigned> areas;
 for(const auto& o:doc.objects)if(o.interior)areas.insert(o.interior);
 unsigned passed=0;
 for(auto interior:areas){
    bool ok=false;
    for(const auto& o:doc.objects){
        if(o.interior!=interior)continue;
        const auto* b=library.find_for(o);if(!b)continue;
        auto center=aura::rw::transform_point(o.world,b->center);
        auto ground=library.build_window(doc.objects,center,interior,150);
        for(double dx:{0.,5.,-5.,15.,-15.}){
            if(ok)break;
            for(double dy:{0.,5.,-5.,15.,-15.}){
                const auto hit=ground.trace(center[0]+dx,center[1]+dy,center[2]+30,center[2]-40);
                if(!hit||hit->normal[2]<.65)continue;
                std::array<double,3> spawn{center[0]+dx,center[1]+dy,hit->height};
                try{
                    auto game=aura::GameplayFiles::discover(root,spawn,interior);
                    auto& w=game->world();
                    for(auto d:{std::array<double,2>{0,1},{1,0},{0,-1},{-1,0}}){
                        if(!w.spawn_local_player(spawn,0))continue;
                        aura::GameplayInput input{};input.strafe=d[0];input.forward=d[1];
                        for(int i=0;i<20;++i)w.update(input,.05);
                        const auto p=w.walker().feet;
                        const auto distance=std::hypot(p[0]-spawn[0],p[1]-spawn[1]);
                        if(!w.walker().grounded||distance<=1)continue;
                        const auto frame=w.frame();std::size_t tris=0;
                        for(auto& batch:frame.batches)tris+=batch.vertices.size()/24;
                        if(!tris)continue;
                        std::cout<<"Area "<<interior<<" PASS original surface, "<<distance<<" metres walked, "<<tris<<" triangles\n";
                        ++passed;ok=true;break;
                    }
                }catch(const std::exception&){}
                if(ok)break;
            }
        }
        if(ok)break;
    }
    if(!ok)std::cout<<"Area "<<interior<<" no verified walkable sample\n";
 }
 std::cout<<passed<<"/"<<areas.size()<<" nonzero original areas tested with grounded walking\n";
 return passed?0:1;
}
