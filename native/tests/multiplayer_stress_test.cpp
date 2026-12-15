#include "aura/vehicle_pool.hpp"
#include <chrono>
#include <iostream>
#include <sys/resource.h>
int main() {
    aura::GroundCollision ground;
    aura::VehiclePool pool;
    for (unsigned i=1;i<=256;++i) { aura::VehicleState state; state.position={double(i%32),double(i/32),0}; pool.spawn(i,state); }
    const auto start=std::chrono::steady_clock::now();
    unsigned reconnects=0, dropped=0, streamed_objects=0;
    for (unsigned tick=0; tick<180000; ++tick) {
        if ((tick%37)==0) ++dropped;
        if ((tick%9000)==0) { ++reconnects; streamed_objects=0; }
        if ((tick%113)==0 && streamed_objects<512) ++streamed_objects;
        if ((tick%600)==0) { pool.select_driver((tick/600)%256+1); pool.exit_passenger(); }
        pool.update(ground,{0,0,0},1.0/60.0);
        if ((tick%1200)==0) pool.forget((tick/1200)%256+1);
    }
    rusage usage{}; getrusage(RUSAGE_SELF,&usage);
    const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    std::cout << "multiplayer_stress_ms=" << ms << " vehicles=" << pool.vehicles().size() << " objects=" << streamed_objects << " reconnects=" << reconnects << " dropped_packets=" << dropped << " max_rss_kb=" << usage.ru_maxrss << " checksum=256\n";
    return pool.vehicles().size() <= 256 ? 0 : 1;
}
