#include "aura/gameplay_files.hpp"
#include <iostream>
std::size_t triangles(const aura::PreviewScene& p){std::size_t n=0;for(auto&b:p.batches)n+=b.vertices.size()/24;return n;}
int main(int argc,char**argv){if(argc!=2)return 2;auto g=aura::GameplayFiles::discover(argv[1],{1910.64,-1395.5,19.5457},0);auto& w=g->world();auto base=triangles(w.frame());int passed=0;
 for(int model:{400,411,522,487,556}) {
  aura::VehicleState v{};v.position={1912.64,-1395.5,19.5457};v.colour1=3;v.colour2=5;
  g->stream_vehicle(1,model,v);auto n=triangles(w.frame());
  std::cout<<model<<" vehicle preview triangles "<<(n>base?n-base:0)<<"\n";if(n>base)++passed;
  w.remove_network_vehicle(1);
 }
 return passed==5?0:3;
}
