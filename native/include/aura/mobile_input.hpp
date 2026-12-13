#pragma once
#include "aura/gameplay.hpp"
#include <mutex>

namespace aura {
// UI thread writes controls; simulation thread consumes one snapshot per tick.
class MobileInput {
public:
    void movement(double x,double y) {
        if(!std::isfinite(x)||!std::isfinite(y))return;
        std::lock_guard<std::mutex> lock(mutex_);
        const double length=std::max(1.0,std::hypot(x,y));
        input_.strafe=x/length; input_.forward=y/length;
    }
    void look(double radians) {
        if(!std::isfinite(radians))return;
        std::lock_guard<std::mutex> lock(mutex_);
        input_.yaw_delta=std::remainder(input_.yaw_delta+
            std::remainder(radians,6.283185307179586),6.283185307179586);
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
    bool held_=false,pending_=false;
};
}
