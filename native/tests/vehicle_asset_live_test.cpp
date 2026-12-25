#include "aura/world.hpp"
#include "TextData.h"
#include <fstream>
#include <iostream>
int main(int argc,char**argv){if(argc!=2)return 2;std::string dir=argv[1];
 sa::IdeDb defs;if(!defs.LoadFile(dir+"/vehicles.ide"))return 3;
 std::ifstream f(dir+"/vehicles.img",std::ios::binary);auto idx=aura::ImgArchive::parse(f);
 int known=0,passed=0;std::size_t triangles=0;
 for(int i=400;i<=611;++i)if(const auto* d=defs.FindVehicle(i)){
  ++known;
  try{
   aura::WorldObject o{i,0,-1,d->model,d->txd,0,{{{1,0,0},{0,1,0},{0,0,1},{0,0,0}}}};
   auto a=aura::read_world_asset(f,idx,o);auto b=aura::make_preview_scene(a.scene,a.textures);
   std::size_t n=0;for(auto& batch:b.batches)n+=batch.vertices.size()/24;
   if(!n)throw std::runtime_error("empty preview");++passed;triangles+=n;
  }catch(const std::exception& e){std::cout<<"FAIL "<<i<<" "<<e.what()<<"\n";}
 }
 std::cout<<passed<<"/"<<known<<" original vehicle models preview-decoded; "<<triangles<<" aggregate triangles\n";
 return known>=200&&passed==known?0:4;
}
