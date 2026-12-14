#pragma once
#include "aura/vehicle.hpp"
#include <map>
#include <optional>
#include <cstdint>
namespace aura {
class VehiclePool {
public:
    using Id=std::uint32_t;
    void spawn(Id id,VehicleState state) {
        if(!id||vehicles_.size()>=256||vehicles_.count(id)||
           !std::isfinite(state.yaw)||!std::isfinite(state.speed)||
           !std::all_of(state.position.begin(),state.position.end(),[](double v){return std::isfinite(v);}))
            throw std::runtime_error("Invalid vehicle spawn");
        vehicles_.emplace(id,state);
    }
    bool remove(Id id) {
        if(driver_==id)return false;
        return vehicles_.erase(id)!=0;
    }
    void forget(Id id) {
        if (driver_ == id) driver_.reset();
        vehicles_.erase(id);
    }
    void select_driver(std::optional<Id> id) {
        if (!id || vehicles_.count(*id)) driver_ = id;
    }
    bool set_remote_pose(Id id, const std::array<double, 3>& position, double heading) {
        auto found = vehicles_.find(id);
        if (driver_ == id || found == vehicles_.end()) return false;
        found->second.position = position;
        found->second.yaw = heading;
        found->second.open_sa_physics.reset();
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
                driver_.reset();
                return WalkerState{{x,y,floor->height},0,true};
            }
        }
        return {};
    }
    void update(const GroundCollision& ground,VehicleInput input,double seconds){
        if(driver_)step_vehicle(vehicles_.at(*driver_),ground,input,seconds);
    }
    std::optional<Id> driver() const{return driver_;}
    const std::map<Id,VehicleState>& vehicles() const{return vehicles_;}
private:
    std::map<Id,VehicleState> vehicles_;
    std::optional<Id> driver_;
};
}
