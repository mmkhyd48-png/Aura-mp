#include "aura/gameplay_session.hpp"
#include <cmath>
#include <iostream>

static std::size_t triangles(const aura::PreviewScene& frame) {
    std::size_t n=0;for(const auto& batch:frame.batches)n+=batch.vertices.size()/24;return n;
}
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    const std::array<double,3> spawn{1910.64,-1395.5,19.5457};
    aura::GameplaySession game(argv[1],spawn,0,false);
    if(!game.starter_vehicle_available())return 3;
    const auto original=game.player().feet;
    const auto initial_triangles=triangles(game.frame());
    if(!game.toggle_vehicle()||!game.driving())return 4;
    for(int i=0;i<80;++i){game.input().stance(true,false);game.tick(.05);}
    game.input().stance(false,true);
    for(int i=0;i<60;++i)game.tick(.05);
    game.input().stance(false,false);
    if(!game.toggle_vehicle()||game.driving())return 5;
    const auto result=game.player().feet;
    const double distance=std::hypot(result[0]-original[0],result[1]-original[1]);
    std::cout<<"Original offline vehicle: triangles "<<initial_triangles<<" displacement "<<distance
             <<" exit "<<result[0]<<","<<result[1]<<","<<result[2]<<"\n";
    return initial_triangles&&distance>3&&std::isfinite(result[2])?0:6;
}
