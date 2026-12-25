#include "aura/traffic.hpp"
#include <cassert>
int main() {
    PathData paths;
    paths.areas[0].nodes.push_back({0,0,0,0,0,0,16,0,false,false,false,false,false,false,100,0,true});
    paths.areas[0].nodes.push_back({10,0,0,0,0,1,16,0,false,false,false,false,false,false,100,0,true});
    aura::TrafficSimulation traffic(&paths);
    assert(traffic.spawn({0,0,0}, true, 5));
    traffic.update(.25); assert(traffic.agents().size() == 1);
    assert(traffic.agents()[0].position[0] >= 0);
    // Cross-area original topology, and no ambient simulation on servers.
    PathData crossing;
    crossing.areas[2].nodes.push_back({0,0,0,0,2,0,16,1,false,false,false,false,false,false,100,0,true});
    crossing.areas[3].nodes.push_back({10,0,0,0,3,0,16,1,false,false,false,false,false,false,100,0,true});
    crossing.areas[2].links.push_back({3,0});
    crossing.areas[3].links.push_back({2,0});
    aura::TrafficSimulation linked(&crossing);
    if(!linked.spawn({0,0,0},true,5))return 1;
    for(int i=0;i<4;++i)linked.update(.25);
    if(linked.agents().size()!=1||linked.agents()[0].area!=3||linked.agents()[0].position[0]<3)return 2;
    linked.set_authority(aura::TrafficSimulation::Authority::server_managed);
    if(!linked.agents().empty()||linked.spawn({0,0,0},true,5))return 3;
    return 0;
}
