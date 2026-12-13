#pragma once
#include "aura/collision.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace aura {
struct VehicleHandling {
    double acceleration=5, braking=12, forward_limit=25, reverse_limit=8;
    double wheelbase=2.6, steering_angle=0.5, rolling_drag=0.3, speed_drag=0.04;
    void validate() const {
        for(double v:{acceleration,braking,forward_limit,reverse_limit,wheelbase,steering_angle,rolling_drag,speed_drag})
            if(!std::isfinite(v)||v<0||v>1000)throw std::runtime_error("Invalid vehicle handling");
        if(wheelbase<0.5||steering_angle>1.2||forward_limit<=0||reverse_limit<=0)
            throw std::runtime_error("Invalid vehicle handling limits");
    }
};
struct VehicleState {
    std::array<double,3> position{};
    double yaw=0, speed=0;
    VehicleHandling handling{};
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
    state.handling.validate();
    const auto& h=state.handling;
    if(seconds==0)return;
    auto next=state;
    const unsigned steps=static_cast<unsigned>(std::ceil(seconds*120));
    const double dt=seconds/steps;
    for(unsigned i=0;i<steps;++i) {
        next.speed=std::clamp(next.speed+input.throttle*h.acceleration*dt,-h.reverse_limit,h.forward_limit);
        const double loss=(input.brake*h.braking+h.rolling_drag+h.speed_drag*std::abs(next.speed))*dt;
        next.speed=std::copysign(std::max(0.0,std::abs(next.speed)-loss),next.speed);
        next.yaw=std::remainder(next.yaw+next.speed*std::tan(input.steering*h.steering_angle)/h.wheelbase*dt,6.283185307179586);
        const double x=next.position[0]+std::cos(next.yaw)*next.speed*dt;
        const double y=next.position[1]+std::sin(next.yaw)*next.speed*dt;
        const auto floor=ground.trace(x,y,next.position[2]+0.5,next.position[2]-1);
        if(!floor||floor->normal[2]<0.65){next.speed=0;break;}
        next.position={x,y,floor->height};
    }
    state=next;
}
}
