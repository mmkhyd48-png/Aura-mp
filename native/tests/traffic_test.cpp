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
    return 0;
}
