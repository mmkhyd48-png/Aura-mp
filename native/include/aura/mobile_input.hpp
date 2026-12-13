#pragma once
#include "aura/gameplay.hpp"
#include <mutex>

namespace aura {
// UI thread writes controls; simulation thread consumes one snapshot per tick.
class MobileInput {
public:
    void configure(double deadzone,double sensitivity) {
        if(!std::isfinite(deadzone)||deadzone<0||deadzone>=0.95||
           !std::isfinite(sensitivity)||sensitivity<=0||sensitivity>5)
            throw std::runtime_error("Invalid input settings");
        std::lock_guard<std::mutex> lock(mutex_);
        deadzone_=deadzone; sensitivity_=sensitivity;
        input_.strafe=0; input_.forward=0; input_.yaw_delta=0;
    }
    void movement(double x,double y) {
        if(!std::isfinite(x)||!std::isfinite(y))return;
        std::lock_guard<std::mutex> lock(mutex_);
        const double scale=std::max({1.0,std::abs(x),std::abs(y)});
        x/=scale; y/=scale;
        const double length=std::hypot(x,y);
        const double magnitude=std::min(1.0,length*scale);
        const double gain=length>0?std::max(0.0,magnitude-deadzone_)/((1-deadzone_)*length):0;
        input_.strafe=x*gain; input_.forward=y*gain;
    }
    void look(double radians) {
        if(!std::isfinite(radians))return;
        std::lock_guard<std::mutex> lock(mutex_);
        input_.yaw_delta=std::remainder(input_.yaw_delta+
            std::remainder(radians,6.283185307179586)*sensitivity_,6.283185307179586);
    }
    void jump(bool pressed) {
        std::lock_guard<std::mutex> lock(mutex_);
        if(pressed&&!held_)pending_=true;
        held_=pressed;
    }
    void stance(bool sprint,bool crouch) {
        std::lock_guard<std::mutex> lock(mutex_);
        input_.sprint=sprint; input_.crouch=crouch;
    }
    void enter_exit() {
        std::lock_guard<std::mutex> lock(mutex_);
        input_.enter_exit=true;
    }
    GameplayInput consume() {
        std::lock_guard<std::mutex> lock(mutex_);
        auto result=input_;
        result.jump=held_||pending_;
        result.jump_edge=pending_;
        pending_=false;
        input_.yaw_delta=0;
        input_.enter_exit=false;
        return result;
    }
    void reset() {
        std::lock_guard<std::mutex> lock(mutex_);
        input_={};held_=false;pending_=false;
    }
private:
    std::mutex mutex_;
    GameplayInput input_{};
    double deadzone_=0,sensitivity_=1;
    bool held_=false,pending_=false;
};
}
