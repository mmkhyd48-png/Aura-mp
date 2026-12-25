#pragma once
#include "aura/collision.hpp"
#include "VehiclePhysics.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <utility>
#include <stdexcept>

namespace aura {
struct VehicleHandling {
    double acceleration=5, braking=12, forward_limit=25, reverse_limit=8;
    double wheelbase=2.6, steering_angle=0.5, rolling_drag=0.3, speed_drag=0.04;
    std::optional<HandlingData> open_sa;
    std::array<vp::V3,4> open_sa_wheels{{{-0.85f,1.4f,-0.45f},{-0.85f,-1.4f,-0.45f},{0.85f,1.4f,-0.45f},{0.85f,-1.4f,-0.45f}}};
    float open_sa_wheel_size=0.7f;
    void use_open_sa(HandlingData data, std::array<vp::V3,4> wheels,
                     float wheel_size = 0.7f) {
        open_sa=std::move(data); open_sa_wheels=wheels; open_sa_wheel_size=wheel_size;
    }
    void use_open_sa(HandlingData data) { use_open_sa(std::move(data), open_sa_wheels, open_sa_wheel_size); }
    void validate() const {
        for(double v:{acceleration,braking,forward_limit,reverse_limit,wheelbase,steering_angle,rolling_drag,speed_drag})
            if(!std::isfinite(v)||v<0||v>1000)throw std::runtime_error("Invalid vehicle handling");
        if(wheelbase<0.5||steering_angle>1.2||forward_limit<=0||reverse_limit<=0)
            throw std::runtime_error("Invalid vehicle handling limits");
    }
};
struct VehicleSeat {
    // Model-local GTA coordinates. X is lateral, Y is longitudinal, Z is up.
    std::array<double,3> offset{0,0,0};
    bool occupied=false;
};
struct VehicleState {
    std::array<double,3> position{};
    std::array<double,3> target_position{};
    double yaw=0, speed=0;
    double target_yaw=0, target_age=0;
    std::uint8_t colour1=0, colour2=0, paintjob=0, light_damage=0, tyre_damage=0, siren=0;
    std::uint32_t door_damage=0, panel_damage=0, body_colour1=0, body_colour2=0;
    bool brake_input = false;
    VehicleHandling handling{};
    std::optional<vp::CarPhysics> open_sa_physics;
    std::array<VehicleSeat,3> seats = {VehicleSeat{{-0.65,0.35,0.55},false},
                                       VehicleSeat{{0.65,0.35,0.55},false},
                                       VehicleSeat{{0.65,-0.35,0.55},false}};
    // Damage masks are authoritative visual state.  Renderers can use these
    // helpers without inventing component names or proprietary mappings.
    bool door_damaged(unsigned component) const noexcept { return component < 32 && (door_damage & (1u << component)) != 0; }
    bool panel_damaged(unsigned component) const noexcept { return component < 32 && (panel_damage & (1u << component)) != 0; }
    bool light_damaged(unsigned component) const noexcept { return component < 8 && (light_damage & (1u << component)) != 0; }
    bool tyre_damaged(unsigned wheel) const noexcept { return wheel < 8 && (tyre_damage & (1u << wheel)) != 0; }
    bool siren_active() const noexcept { return siren != 0; }
    bool brake_lights_active() const noexcept { return speed < -0.01 || brake_input; }
    void set_brake_lights(bool active) noexcept { brake_input = active; }
    void repair() noexcept { door_damage = panel_damage = 0; light_damage = tyre_damage = 0; }
    double engine_rpm(double throttle = 0) const {
        return std::clamp(900.0 + std::abs(speed) * 180.0 + std::clamp(throttle,0.0,1.0) * 2200.0, 700.0, 7000.0);
    }
    void set_seat(std::size_t index, std::array<double,3> offset) {
        if(index>=seats.size()||!std::all_of(offset.begin(),offset.end(),[](double v){return std::isfinite(v)&&std::abs(v)<10;}))
            throw std::runtime_error("Invalid vehicle seat");
        seats[index].offset=offset;
    }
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
    if (state.handling.open_sa) {
        if (!state.open_sa_physics) {
            // A server may supply a spawn at the road surface rather than
            // at the model origin. Avoid initializing suspension probes below
            // that road, where they could contact a lower roadway instead.
            if(const auto floor=ground.trace(state.position[0],state.position[1],state.position[2]+0.25,state.position[2]-0.3);
               floor&&floor->normal[2]>=0.65&&state.position[2]<=floor->height+0.15) {
                float lowest=state.handling.open_sa_wheels[0].z;
                for(const auto& wheel:state.handling.open_sa_wheels)lowest=std::min(lowest,wheel.z);
                const auto offset=std::clamp(double(state.handling.open_sa_wheel_size)*0.5-double(lowest),0.1,3.0);
                state.position[2]=floor->height+offset;
            }
            state.open_sa_physics.emplace();
            state.open_sa_physics->init(*state.handling.open_sa, state.handling.open_sa_wheels.data(),
                                        state.handling.open_sa_wheel_size);
            state.open_sa_physics->place({static_cast<float>(state.position[0]),
                                          static_cast<float>(state.position[1]),
                                          static_cast<float>(state.position[2])},
                                         static_cast<float>(state.yaw));
        }
        vp::Input upstream{static_cast<float>(input.throttle), static_cast<float>(input.brake),
                           static_cast<float>(input.steering), false};
        const vp::GroundFn surface = [&ground](float x, float y, float from, float to, vp::GroundHit& hit) {
            const auto floor=ground.trace(x,y,from,to);
            if(!floor)return false;
            hit.z=static_cast<float>(floor->height);
            hit.normal={static_cast<float>(floor->normal[0]),static_cast<float>(floor->normal[1]),static_cast<float>(floor->normal[2])};
            hit.adhesion=4.5f;
            return true;
        };
        // Keep the upstream solver at its documented 50 Hz tick size. Splitting
        // long host frames makes a 100 ms update equivalent to five 20 ms
        // updates and avoids frame-rate-dependent suspension impulses.
        double remaining = seconds;
        while (remaining > 0) {
            const auto slice = std::min(remaining, 1.0 / 50.0);
            state.open_sa_physics->step(static_cast<float>(slice * 50.0), upstream, surface);
            remaining -= slice;
        }
        state.position={state.open_sa_physics->pos.x,state.open_sa_physics->pos.y,state.open_sa_physics->pos.z};
        state.yaw=std::atan2(-state.open_sa_physics->fwd.x,state.open_sa_physics->fwd.y);
        state.speed=state.open_sa_physics->forwardSpeed()*50.0;
        return;
    }
    const auto& h=state.handling;
    if(seconds==0)return;
    auto next=state;
    const auto frame_steps=static_cast<unsigned>(std::ceil(seconds*120));
    // Keep each kinematic sweep below 10 cm so thin walls cannot be crossed
    // when a vehicle is travelling at its forward-speed limit.
    const auto distance_steps=static_cast<unsigned>(std::ceil(std::abs(state.speed)*seconds/0.1));
    const unsigned steps=std::max(1u,std::max(frame_steps,distance_steps));
    const double dt=seconds/steps;
    for(unsigned i=0;i<steps;++i) {
        next.speed=std::clamp(next.speed+input.throttle*h.acceleration*dt,-h.reverse_limit,h.forward_limit);
        const double loss=(input.brake*h.braking+h.rolling_drag+h.speed_drag*std::abs(next.speed))*dt;
        next.speed=std::copysign(std::max(0.0,std::abs(next.speed)-loss),next.speed);
        next.yaw=std::remainder(next.yaw+next.speed*std::tan(input.steering*h.steering_angle)/h.wheelbase*dt,6.283185307179586);
        const double x=next.position[0]+std::cos(next.yaw)*next.speed*dt;
        const double y=next.position[1]+std::sin(next.yaw)*next.speed*dt;
        const auto resolved=ground.resolve_horizontal(x,y,next.position[2],1.1);
        const double resolved_x=resolved[0], resolved_y=resolved[1];
        const auto floor=ground.trace(resolved_x,resolved_y,next.position[2]+0.5,next.position[2]-1);
        if(!floor||floor->normal[2]<0.65){next.speed=0;break;}
        if(std::hypot(resolved_x-x,resolved_y-y)>0.2) next.speed=0;
        next.position={resolved_x,resolved_y,floor->height};
    }
    state=next;
}
}
