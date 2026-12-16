#pragma once
#include "aura/vehicle.hpp"
#include <map>
#include <optional>
#include <cstdint>
namespace aura {
class VehiclePool {
public:
    using Id=std::uint32_t;
    enum class Transition : std::uint8_t { none, entering, seated, exiting };
    Transition transition() const noexcept { return transition_; }
    void reset_occupancy() noexcept {
        driver_.reset(); passenger_.reset(); passenger_seat_=0;
        transition_=Transition::none; transition_time_=0; last_driver_=false;
    }
    double transition_time() const noexcept { return transition_time_; }
    bool exiting_driver() const noexcept { return transition_==Transition::exiting && last_driver_; }
    void spawn(Id id,VehicleState state) {
        if(!id||vehicles_.size()>=256||vehicles_.count(id)||
           !std::isfinite(state.yaw)||!std::isfinite(state.speed)||
           !std::all_of(state.position.begin(),state.position.end(),[](double v){return std::isfinite(v);}))
            throw std::runtime_error("Invalid vehicle spawn");
        state.target_position = state.position; state.target_yaw = state.yaw;
        vehicles_.emplace(id,state);
    }
    bool remove(Id id) {
        if(driver_==id)return false;
        return vehicles_.erase(id)!=0;
    }
    void forget(Id id) {
        if (driver_ == id) driver_.reset();
        forget_passenger(id);
        vehicles_.erase(id);
        if (!driver_ && !passenger_) transition_=Transition::none;
    }
    void select_driver(std::optional<Id> id) {
        if (id == driver_ || (id && !vehicles_.count(*id))) return;
        if (id) exit_passenger();
        driver_ = id;
        last_driver_=!id;
        transition_ = id ? Transition::entering : Transition::exiting;
        transition_time_ = 0;
    }
    bool enter_passenger(const std::array<double,3>& feet, std::uint8_t seat = 1) {
        if (driver_ || passenger_) return false;
        double nearest = 3; std::optional<Id> candidate;
        for (const auto& item : vehicles_) {
            const auto& p = item.second.position;
            const auto distance = std::hypot(p[0]-feet[0], p[1]-feet[1], p[2]-feet[2]);
            if (distance < nearest && std::abs(item.second.speed) < 1) { nearest = distance; candidate = item.first; }
        }
        if (!candidate) return false;
        last_driver_ = false;
        passenger_ = *candidate; passenger_seat_ = std::clamp<std::uint8_t>(seat, 1, 3); transition_=Transition::entering; transition_time_=0; return true;
    }
    std::optional<Id> passenger() const { return passenger_; }
    std::uint8_t passenger_seat() const { return passenger_seat_; }
    std::optional<std::array<double,3>> passenger_position() const {
        if(!passenger_) return {};
        const auto found=vehicles_.find(*passenger_); if(found==vehicles_.end()) return {};
        return seat_position(found->second, passenger_seat_);
    }
    static std::optional<std::array<double,3>> seat_position(const VehicleState& v, unsigned seat) {
        if (seat > v.seats.size()) return {};
        auto o=v.seats[seat ? seat-1 : 0].offset;
        if (!seat) o[0] = -o[0]; // Mirror the front passenger when no driver anchor exists.
        const auto c=std::cos(v.yaw), s=std::sin(v.yaw);
        return std::array<double,3>{v.position[0]+c*o[1]-s*o[0],v.position[1]+s*o[1]+c*o[0],v.position[2]+o[2]};
    }
    void exit_passenger() { if (passenger_) { transition_=Transition::exiting; transition_time_=0; } passenger_.reset(); passenger_seat_ = 0; }
    bool set_remote_pose(Id id, const std::array<double, 3>& position, double heading) {
        auto found = vehicles_.find(id);
        if (driver_ == id || found == vehicles_.end()) return false;
        found->second.target_position = position;
        found->second.target_yaw = heading;
        found->second.target_age = 0;
        return true;
    }
    bool enter(const std::array<double,3>& feet) {
        return enter(feet, [](Id) { return true; });
    }
    template <class Available>
    bool enter(const std::array<double,3>& feet, Available available) {
        if(driver_)return false;
        double nearest=3;
        std::optional<Id> candidate;
        for(const auto& item:vehicles_){
            const auto& p=item.second.position;
            const double distance=std::hypot(p[0]-feet[0],p[1]-feet[1],p[2]-feet[2]);
            if(distance<nearest&&std::abs(item.second.speed)<1&&available(item.first)){
                nearest=distance;candidate=item.first;
            }
        }
        driver_=candidate;
        if (driver_) { transition_=Transition::entering; transition_time_=0; }
        return driver_.has_value();
    }
    std::optional<WalkerState> exit(const GroundCollision& ground) {
        if(!driver_)return {};
        const auto& v=vehicles_.at(*driver_);
        if(std::abs(v.speed)>1)return {};
        for(double side:{1.0,-1.0}){
            const double x=v.position[0]-side*2*std::sin(v.yaw);
            const double y=v.position[1]+side*2*std::cos(v.yaw);
            const auto floor=ground.trace(x,y,v.position[2]+1,v.position[2]-2);
            if(floor&&floor->normal[2]>=0.65){
                driver_.reset(); last_driver_=true; transition_=Transition::exiting; transition_time_=0;
                return WalkerState{{x,y,floor->height},0,true};
            }
        }
        return {};
    }
    void update(const GroundCollision& ground,VehicleInput input,double seconds){
        if (transition_ != Transition::none) {
            transition_time_ += seconds;
            if (transition_time_ >= 0.25) transition_ = (transition_ == Transition::entering) ? Transition::seated : Transition::none;
        }
        if(driver_) {
            auto& local = vehicles_.at(*driver_);
            local.set_brake_lights(input.brake > 0.01);
            step_vehicle(local,ground,input,seconds);
            // Four-wheel average contact approximated by corner traces keeps
            // the openSA integrator stable on uneven COL faces.
            double height = 0; unsigned contacts = 0;
            for (double sx : {-1.0, 1.0}) for (double sy : {-1.0, 1.0}) {
                const double x=local.position[0]+std::cos(local.yaw)*sx*0.8-std::sin(local.yaw)*sy*1.2;
                const double y=local.position[1]+std::sin(local.yaw)*sx*0.8+std::cos(local.yaw)*sy*1.2;
                if (const auto hit=ground.trace(x,y,local.position[2]+1,local.position[2]-2)) { height+=hit->height; ++contacts; }
            }
            if (contacts) { height/=contacts; const double error=height-local.position[2]; local.position[2]+=std::clamp(error,-seconds*4.0,seconds*4.0); local.speed*=std::clamp(1.0-std::abs(error)*0.15,0.0,1.0); }
        }
        for (auto& item : vehicles_) if (!driver_ || item.first != *driver_) {
            auto& remote = item.second;
            remote.target_age = std::min(2.0, remote.target_age + seconds);
            const double blend = std::clamp(seconds * (remote.target_age > .25 ? 8.0 : 12.0), 0.0, 1.0);
            for (unsigned axis=0; axis<3; ++axis) {
                remote.position[axis] += (remote.target_position[axis]-remote.position[axis])*blend;
                remote.position[axis] += std::clamp((remote.target_position[axis]-remote.position[axis])/std::max(seconds,1e-3),-30.0,30.0)*seconds*std::min(.2,remote.target_age);
            }
            const double delta=std::remainder(remote.target_yaw-remote.yaw,6.283185307179586);
            remote.yaw += delta*blend;
        }
        // Resolve low-speed vehicle contacts deterministically. Network poses
        // remain authoritative because only the locally driven vehicle moves.
        if(driver_) {
            auto& local=vehicles_.at(*driver_);
            for(auto& item:vehicles_) if(item.first!=*driver_) {
                auto& other=item.second;
                const double dx=local.position[0]-other.position[0], dy=local.position[1]-other.position[1];
                const double distance=std::hypot(dx,dy), minimum=2.2;
                if(distance<minimum && distance>1e-6) {
                    const double nx=dx/distance, ny=dy/distance, push=(minimum-distance)*.5;
                    local.position[0]+=nx*push; local.position[1]+=ny*push;
                    other.position[0]-=nx*push; other.position[1]-=ny*push;
                    local.speed*=.35; other.speed*=.5;
                }
            }
        }
    }
    std::optional<Id> driver() const{return driver_;}
    void forget_passenger(Id id) { if (passenger_ == id) exit_passenger(); }
    const std::map<Id,VehicleState>& vehicles() const{return vehicles_;}
    std::map<Id,VehicleState>& vehicles_mutable() noexcept { return vehicles_; }
private:
    std::map<Id,VehicleState> vehicles_;
    std::optional<Id> driver_;
    std::optional<Id> passenger_;
    std::uint8_t passenger_seat_ = 0;
    Transition transition_ = Transition::none;
    double transition_time_ = 0;
    bool last_driver_ = false;
};
}
