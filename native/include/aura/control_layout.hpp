#pragma once
#include <array>
#include <cmath>
#include <algorithm>
namespace aura {
enum class ControlContext { on_foot, driving, swimming, aircraft, boat };
enum class ControlAction { movement, camera, sprint, jump, crouch, interact, enter_exit, steer, accelerate, brake, handbrake, horn, ascend, descend, menu, chat, fire, aim };
struct ControlSlot {
    ControlAction action;
    float x,y,radius;
};
struct ControlLayout {
    std::array<ControlSlot,14> slots{};
    unsigned count=0;
    void add(ControlAction action,float x,float y,float radius) {
        if(count<slots.size()) slots[count++]={action,x,y,radius};
    }
};
inline ControlLayout default_controls(ControlContext context) {
    using A=ControlAction;
    ControlLayout l;
    l.add(A::menu,.06f,.35f,.035f);
    l.add(A::chat,.15f,.35f,.035f);
    l.add(A::camera,.94f,.32f,.045f);
    if(context==ControlContext::on_foot || context==ControlContext::swimming) {
        l.add(A::movement,.12f,.78f,.10f);
        l.add(A::sprint,.93f,.85f,.065f);
        l.add(A::jump,.81f,.70f,.052f);
        l.add(A::interact,.72f,.58f,.042f);
        if(context==ControlContext::on_foot) {
            l.add(A::crouch,.73f,.86f,.045f);
            l.add(A::enter_exit,.93f,.45f,.05f);
            l.add(A::fire,.93f,.64f,.06f);
            l.add(A::aim,.81f,.50f,.045f);
        } else {
            l.add(A::ascend,.72f,.55f,.045f);
            l.add(A::descend,.72f,.85f,.045f);
        }
    } else {
        l.add(A::steer,.12f,.78f,.10f);
        l.add(A::accelerate,.93f,.84f,.06f);
        l.add(A::brake,.79f,.84f,.065f);
        l.add(A::enter_exit,.93f,.45f,.05f);
        if(context==ControlContext::aircraft) {
            l.add(A::ascend,.78f,.58f,.045f);
            l.add(A::descend,.65f,.70f,.045f);
        } else {
            l.add(A::handbrake,.93f,.65f,.05f);
            l.add(A::horn,.79f,.65f,.048f);
        }
    }
    return l;
}
// Centers use normalized safe-area coordinates; radii use the shorter dimension.
inline bool control_hit(const ControlSlot& slot,float x,float y,float width,float height) {
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(width)||!std::isfinite(height)||width<=0||height<=0)return false;
    return std::hypot(x-slot.x*width,y-slot.y*height)<=slot.radius*std::min(width,height);
}
}
