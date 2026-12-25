#include "aura/world.hpp"
#include <fstream>
#include <iostream>
#include <set>
#include <limits>
#include <iomanip>
#include <cmath>
std::vector<uint8_t> read(std::string p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char**argv){if(argc!=3)return 2;std::string dir=argv[1];auto ide=read(dir+"/section.ide"),ipl=read(dir+"/section.ipl");auto doc=aura::read_world_document({(char*)ide.data(),ide.size()},{ipl.data(),ipl.size()});std::ifstream f(dir+"/section.img",std::ios::binary);auto idx=aura::ImgArchive::parse(f);std::ofstream out(argv[2]);out<<std::setprecision(10);
 std::set<std::string> done;size_t pass=0,failed=0;
 for(auto o:doc.objects){if(!done.insert(o.model).second)continue;o.world={{{1,0,0},{0,1,0},{0,0,1},{0,0,0}}};
  try{auto a=aura::read_world_asset(f,idx,o);std::array<double,3> lo{1e99,1e99,1e99},hi{-1e99,-1e99,-1e99};size_t count=0;
   for(auto& atom:a.scene.atomics){auto& mesh=a.scene.meshes.at(atom.mesh);auto& frame=a.scene.frames.at(atom.frame);for(auto& v:mesh.vertices){auto p=aura::rw::transform_point(frame.world,{v.position[0],v.position[1],v.position[2]});for(int j=0;j<3;j++){lo[j]=std::min(lo[j],p[j]);hi[j]=std::max(hi[j],p[j]);}++count;}}
   if(!count)throw std::runtime_error("empty mesh");
   std::array<double,3> c{};for(int j=0;j<3;j++)c[j]=(lo[j]+hi[j])/2;
   auto r=std::hypot(hi[0]-c[0],hi[1]-c[1],hi[2]-c[2]);if(!(r>0&&r<10000))throw std::runtime_error("invalid bounds");
   out<<o.model<<" "<<c[0]<<" "<<c[1]<<" "<<c[2]<<" "<<r<<"\n";++pass;
  }catch(const std::exception&){++failed;}
 }
 std::cout<<pass<<" original model bounds exported, "<<failed<<" failed\n";return pass?0:3;
}
