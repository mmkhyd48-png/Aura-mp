#pragma once
#include "aura/gameplay.hpp"
#include <mutex>

namespace aura {
// UI thread writes controls; simulation thread consumes one snapshot per tick.
class MobileInput {
public:
    // Preserve one bounded motion sample when a very slow simulation did not
    // consume any of a completed touch. Normal held input is unchanged.
    void retain_unconsumed_motion(bool enabled) {
        std::lock_guard<std::mutex> lock(mutex_);
        retain_motion_=enabled;motion_pending_=false;motion_consumed_=false;
    }
    void configure(double deadzone,double sensitivity) {
        if(!std::isfinite(deadzone)||deadzone<0||deadzone>=0.95||
           !std::isfinite(sensitivity)||sensitivity<=0||sensitivity>5)
            throw std::runtime_error("Invalid input settings");
        std::lock_guard<std::mutex> lock(mutex_);
        deadzone_=deadzone; sensitivity_=sensitivity;
        input_.strafe=0; input_.forward=0; input_.yaw_delta=0; input_.pitch_delta=0; motion_pending_=false;motion_consumed_=false;
    }
    void movement(double x,double y) {
        if(!std::isfinite(x)||!std::isfinite(y))return;
        std::lock_guard<std::mutex> lock(mutex_);
        const double scale=std::max({1.0,std::abs(x),std::abs(y)});
        x/=scale; y/=scale;
        const double length=std::hypot(x,y);
        const double magnitude=std::min(1.0,length*scale);
        const double gain=length>0?std::max(0.0,magnitude-deadzone_)/((1-deadzone_)*length):0;
        const bool was_active=std::hypot(input_.strafe,input_.forward)>0.05;
        input_.strafe=x*gain; input_.forward=y*gain;
        const bool active=std::hypot(input_.strafe,input_.forward)>0.05;
        if(retain_motion_&&active) {
            if(!was_active)motion_consumed_=false;
            if(!motion_consumed_) {
                latched_strafe_=input_.strafe;latched_forward_=input_.forward;motion_pending_=true;
            }
        }
    }
    void look(double radians,double pitch=0) {
        if(!std::isfinite(radians)||!std::isfinite(pitch))return;
        std::lock_guard<std::mutex> lock(mutex_);
        input_.yaw_delta=std::remainder(input_.yaw_delta+
            std::remainder(radians,6.283185307179586)*sensitivity_,6.283185307179586);
        input_.pitch_delta=std::clamp(input_.pitch_delta+pitch*sensitivity_,-1.0,1.0);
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
    void actions(bool fire,bool aim,bool action,bool handbrake,bool horn) {
        std::lock_guard<std::mutex> lock(mutex_);
        if(fire&&!input_.fire)pending_fire_=true;
        if(action&&!input_.action)pending_action_=true;
        if(horn&&!input_.horn)pending_horn_=true;
        input_.fire=fire;input_.aim=aim;input_.action=action;
        input_.handbrake=handbrake;input_.horn=horn;
    }
    void enter_exit() {
        std::lock_guard<std::mutex> lock(mutex_);
        input_.enter_exit=true;
    }
    GameplayInput consume() {
        std::lock_guard<std::mutex> lock(mutex_);
        auto result=input_;
        const bool active=std::hypot(result.strafe,result.forward)>0.05;
        if(retain_motion_&&motion_pending_&&!active) {
            result.strafe=latched_strafe_;result.forward=latched_forward_;
        }
        if(active)motion_consumed_=true;
        motion_pending_=false;
        result.fire=result.fire||pending_fire_;
        result.action=result.action||pending_action_;
        result.horn=result.horn||pending_horn_;
        pending_fire_=pending_action_=pending_horn_=false;
        result.jump=held_||pending_;
        result.jump_edge=pending_;
        pending_=false;
        input_.yaw_delta=0;input_.pitch_delta=0;
        input_.enter_exit=false;
        return result;
    }
    void reset() {
        std::lock_guard<std::mutex> lock(mutex_);
        input_={};held_=false;pending_=false;pending_fire_=pending_action_=pending_horn_=false;motion_pending_=false;motion_consumed_=false;
    }
private:
    std::mutex mutex_;
    GameplayInput input_{};
    double deadzone_=0,sensitivity_=1;
    bool pending_fire_=false,pending_action_=false,pending_horn_=false;
    bool held_=false,pending_=false,retain_motion_=false,motion_pending_=false,motion_consumed_=false;
    double latched_strafe_=0,latched_forward_=0;
};
}
