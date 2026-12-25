#pragma once
#include "aura/collision.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <optional>
#include <cstdint>

namespace aura {
struct GameplayInput {
    double strafe = 0, forward = 0, yaw_delta = 0;
    bool jump = false;
    bool sprint = false, crouch = false;
    bool jump_edge = false;
    bool enter_exit = false;
    double pitch_delta = 0;
    bool fire = false, aim = false, action = false;
    bool handbrake = false, horn = false;
};

// GTA SA mapped function keys, not raw keyboard codes. On-foot and vehicle
// uses differ: horn is crouch (2), brake is jump (32), aim/handbrake is 128.
inline std::uint16_t samp_mobile_keys(const GameplayInput& input,bool driving) noexcept {
    std::uint16_t keys=0;
    if(input.action)keys|=1;
    if(input.fire)keys|=4;
    if(input.sprint)keys|=8;
    if(input.enter_exit)keys|=16;
    if(driving){
        if(input.horn)keys|=2;
        if(input.crouch)keys|=32;
        if(input.handbrake)keys|=128;
    }else{
        if(input.crouch)keys|=2;
        if(input.jump||input.jump_edge)keys|=32;
        if(input.aim)keys|=128;
    }
    return keys;
}

enum class Locomotion { idle, walk, sprint, crouch_idle, crouch_walk, airborne, swimming };

// Platform-neutral controller. Collision ownership and frame scheduling remain
// with the host. Yaw is in radians; Z is up. No wall or camera obstruction yet.
class GameplayController {
public:
    explicit GameplayController(WalkerState initial, double heading = 0)
        : walker_(initial), yaw_(heading), heading_(heading) {}
    void set_water_level(std::optional<double> level) { water_level_ = level; }
    void set_gravity(double gravity) noexcept { if (std::isfinite(gravity) && gravity >= 0.1 && gravity <= 100.0) gravity_ = gravity; }
    double gravity() const noexcept { return gravity_; }
    void update(const GroundCollision& ground, GameplayInput input, double seconds) {
        if (!std::isfinite(input.strafe) || !std::isfinite(input.forward) ||
            !std::isfinite(input.yaw_delta) || !std::isfinite(input.pitch_delta) || !std::isfinite(seconds) ||
            seconds < 0 || seconds > 0.1 ||
            std::abs(input.strafe) > 1 || std::abs(input.forward) > 1)
            throw std::runtime_error("Invalid gameplay input");
        if (seconds == 0) return;
        constexpr double tau = 6.283185307179586;
        const double yaw = std::remainder(yaw_ + std::remainder(input.yaw_delta, tau), tau);
        const double c = std::cos(yaw), s = std::sin(yaw);
        const double scale = std::max(1.0, std::hypot(input.strafe, input.forward));
        const double x = (c * input.forward + s * input.strafe) / scale;
        const double y = (s * input.forward - c * input.strafe) / scale;
        auto next = walker_;
        const bool in_water = water_level_ && next.feet[2] < *water_level_ + 0.75;
        if (in_water) {
            next.vertical_speed = 0;
            next.grounded = false;
            next.feet[2] = std::max(next.feet[2], *water_level_ - 0.35);
        }
        step_walker(next, ground, {std::clamp(x,-1.0,1.0), std::clamp(y,-1.0,1.0)},
                    (input.jump_edge || (input.jump && !jump_held_)) && !input.crouch, seconds,
                    input.crouch ? 1.5 : input.sprint ? 6.0 : 3.5, gravity_);
        walker_ = next;
        yaw_ = yaw;
        pitch_=std::clamp(pitch_+input.pitch_delta,-0.25,0.65);
        const bool moving=std::hypot(x,y)>0.05;
        if(moving) {
            const auto delta=std::remainder(std::atan2(y,x)-heading_,tau);
            heading_=std::remainder(heading_+std::clamp(delta,-12.0*seconds,12.0*seconds),tau);
        }
        locomotion_=in_water?Locomotion::swimming:!next.grounded?Locomotion::airborne:input.crouch?(moving?Locomotion::crouch_walk:Locomotion::crouch_idle):moving?(input.sprint?Locomotion::sprint:Locomotion::walk):Locomotion::idle;
        crouched_ = input.crouch;
        jump_held_ = input.jump;
    }
    const WalkerState& walker() const { return walker_; }
    double yaw() const { return yaw_; }
    double heading() const { return heading_; }
    void set_heading(double heading) noexcept { if (std::isfinite(heading)) yaw_ = heading_ = std::remainder(heading, 6.283185307179586); }
    Locomotion locomotion() const { return locomotion_; }
    PreviewCamera camera() const {
        const auto& p = walker_.feet;
        return {{p[0]-4*std::cos(yaw_), p[1]-4*std::sin(yaw_), p[2]+(crouched_?1.9:2.5)+4*std::tan(pitch_)},
                {p[0], p[1], p[2]+(crouched_?0.7:1.2)}};
    }
private:
    WalkerState walker_;
    double yaw_ = 0, heading_ = 0, pitch_ = 0;
    Locomotion locomotion_=Locomotion::idle;
    bool jump_held_ = false, crouched_ = false;
    std::optional<double> water_level_;
    double gravity_ = 9.81;
};
}
