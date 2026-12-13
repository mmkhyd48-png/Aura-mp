#pragma once
#include "aura/collision.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace aura {
struct VehicleState {
    std::array<double,3> position{};
    double yaw=0, speed=0;
};
struct VehicleInput {
    double throttle=0, brake=0, steering=0;
};
// Low-speed kinematic prototype, not GTA handling or rigid-body physics.
inline void step_vehicle(VehicleState& state,const GroundCollision& ground,
                         VehicleInput input,double seconds) {
    if(!std::isfinite(seconds)||seconds<0||seconds>0.1||
       !std::isfinite(input.throttle)||std::abs(input.throttle)>1||
       !std::isfinite(input.brake)||input.brake<0||input.brake>1||
       !std::isfinite(input.steering)||std::abs(input.steering)>1||
       !std::isfinite(state.speed)||!std::isfinite(state.yaw)||
       !std::all_of(state.position.begin(),state.position.end(),
                    [](double v){return std::isfinite(v);}))
        throw std::runtime_error("Invalid vehicle step");
    if(seconds==0)return;
    auto next=state;
    const unsigned steps=static_cast<unsigned>(std::ceil(seconds*120));
    const double dt=seconds/steps;
    for(unsigned i=0;i<steps;++i) {
        next.speed=std::clamp(next.speed+input.throttle*5*dt,-8.0,25.0);
        const double loss=(input.brake*12+0.3+0.04*std::abs(next.speed))*dt;
        next.speed=std::copysign(std::max(0.0,std::abs(next.speed)-loss),next.speed);
        next.yaw=std::remainder(next.yaw+next.speed*std::tan(input.steering*0.5)/2.6*dt,6.283185307179586);
        const double x=next.position[0]+std::cos(next.yaw)*next.speed*dt;
        const double y=next.position[1]+std::sin(next.yaw)*next.speed*dt;
        const auto floor=ground.trace(x,y,next.position[2]+0.5,next.position[2]-1);
        if(!floor||floor->normal[2]<0.65){next.speed=0;break;}
        next.position={x,y,floor->height};
    }
    state=next;
}
}
