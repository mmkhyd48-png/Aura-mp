#include "aura/gameplay_files.hpp"
#include <cmath>
#include <iostream>
int main(int argc,char**argv){
 if(argc!=2)return 2;
 std::string dir=argv[1];
 auto game=aura::GameplayFiles::discover(dir,{1910.64,-1395.5,19.5457},0);
 if(!game->load_default_animated_character(dir))return 3;
 auto& w=game->world();
 const double x=-1472,y=-1734;const double h=game->environment().water_height(x,y);
 if(!std::isfinite(h)||std::abs(h)>100)return 4;
 w.teleport_local({x,y,h-.25},false);
 aura::GameplayInput input{};input.forward=1;
 for(int i=0;i<40;++i)w.update(input,.05);
 const auto p=w.walker().feet;
 const auto frame=w.frame();std::size_t tris=0;
 for(const auto& batch:frame.batches)tris+=batch.vertices.size()/24;
 const double distance=std::hypot(p[0]-x,p[1]-y);
 std::cout<<"Original water height "<<h<<", moved "<<distance<<" metres, surface depth "<<h-p[2]
          <<", swimming="<<(w.locomotion()==aura::Locomotion::swimming)<<", preview triangles "<<tris<<"\n";
 return distance>1&&std::abs(p[2]-h)<1&&w.locomotion()==aura::Locomotion::swimming&&tris>1209?0:5;
}
