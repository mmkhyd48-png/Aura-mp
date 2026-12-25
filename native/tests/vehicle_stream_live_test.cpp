#include "aura/gameplay_files.hpp"
#include <iostream>
std::size_t triangles(const aura::PreviewScene& p){std::size_t n=0;for(auto&b:p.batches)n+=b.vertices.size()/24;return n;}
int main(int argc,char**argv){if(argc!=2)return 2;auto g=aura::GameplayFiles::discover(argv[1],{1910.64,-1395.5,19.5457},0);auto& w=g->world();auto base=triangles(w.frame());int passed=0;
 for(int model:{400,411,522,487,556}) {
  aura::VehicleState v{};v.position={1912.64,-1395.5,19.5457};v.colour1=3;v.colour2=5;
  g->stream_vehicle(1,model,v);auto n=triangles(w.frame());
  std::cout<<model<<" vehicle preview triangles "<<(n>base?n-base:0)<<"\n";if(n>base)++passed;
  if(model==400||model==411) {
   const auto& h=w.vehicle(1).handling;
   const auto& wheel=h.open_sa_wheels[0];
   if(!h.open_sa||!(wheel.x<-.5f&&wheel.y>1&&wheel.z<-.1f)||std::abs(wheel.x+.85f)<0.01f)return 4;
  }
  if(model==411){
   const auto& seat=w.vehicle(1).seats[0].offset;
   // The supplied original Infernus DFF includes a front-seat dummy below
   // the model origin; refuse to silently use the generic tall-car anchor.
   if(!(seat[0]>.45&&seat[0]<.55&&seat[2]<-.15&&seat[2]>-.3))return 5;
   // Original Infernus wheel template has 404 triangles. The visible
   // detailed chassis plus reused template wheels is larger than the VLO.
   if(n<=base+5500)return 6;
  }
  w.remove_network_vehicle(1);
 }
 return passed==5?0:3;
}
