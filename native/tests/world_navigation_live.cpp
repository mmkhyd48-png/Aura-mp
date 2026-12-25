#include "aura/gameplay_session.hpp"
#include <iostream>
#include <cmath>
int main(int argc,char**argv){
 if(argc!=2)return 2;
 const std::array<std::array<double,3>,4> p{{{1910.64,-1395.5,19.5457},{-1951.67,605.585,34.0156},{2046.19,1302.69,9.67188},{119.485,97.1484,1.42969}}};
 const char* labels[]={"LS","SF","LV","country"};
 for(unsigned i=0;i<p.size();++i) {
  aura::GameplaySession game(argv[1],p[i],0,false);
  if(game.navigation_nodes()!=68237||!game.population_ready())return 3;
  const auto roads=game.minimap_road_segments();
  if(roads.empty())return 4;
  for(int step=0;step<170;++step)game.tick(.05);
  if(game.ambient_agents().empty())return 5;
  std::size_t road_agents=0,peds=0;for(const auto& a:game.ambient_agents()){if(a.vehicle)++road_agents;else++peds;}
  std::size_t tris=0;for(auto& b:game.frame().batches)tris+=b.vertices.size()/24;
  std::cout<<labels[i]<<" original road segments "<<roads.size()<<" vehicle agents "<<road_agents<<" ped agents "<<peds<<" triangles "<<tris<<std::endl;
 }
 aura::GameplaySession multiplayer(argv[1],p[0],0,true);
 if(multiplayer.navigation_nodes()!=68237||multiplayer.minimap_road_segments().empty())return 6;
 for(int n=0;n<170;++n)multiplayer.tick(.05);
 if(!multiplayer.ambient_agents().empty()||multiplayer.starter_vehicle_available())return 7;
 std::cout<<"Multiplayer radar retained; no fabricated ambient server actors\n";
 return 0;
}
