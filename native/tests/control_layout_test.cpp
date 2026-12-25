#include "aura/control_layout.hpp"
#include "aura/mobile_input.hpp"
#include <limits>
int main(){
    using namespace aura;
    for(auto context:{ControlContext::on_foot,ControlContext::driving,ControlContext::swimming,ControlContext::aircraft,ControlContext::boat}){
        auto l=default_controls(context);
        if(!l.count||l.count>l.slots.size())return 1;
        for(unsigned i=0;i<l.count;++i){
            auto s=l.slots[i];
            if(s.x<0||s.x>1||s.y<0||s.y>1||s.radius<=0)return 2;
            if(!control_hit(s,s.x*800,s.y*400,800,400))return 3;
            if(control_hit(s,-100,-100,800,400))return 4;
            if(control_hit(s,0,0,0,400))return 5;
            if(control_hit(s,std::numeric_limits<float>::quiet_NaN(),0,800,400))return 6;
            for(unsigned j=0;j<i;++j)if(l.slots[j].action==s.action)return 7;
        }
    }
    GameplayInput input;
    input.fire=true;input.aim=true;input.action=true;input.crouch=true;
    input.sprint=true;input.jump=true;input.enter_exit=true;
    if(samp_mobile_keys(input,false)!=(1|2|4|8|16|32|128))return 8;
    input={};input.sprint=true;input.crouch=true;input.handbrake=true;
    if(samp_mobile_keys(input,true)!=(8|32|128))return 9;
    input={};input.horn=true;
    if(samp_mobile_keys(input,true)!=2||samp_mobile_keys(input,false)!=0)return 10;
    MobileInput mobile;
    mobile.actions(true,true,true,false,true);
    mobile.actions(false,false,false,false,false);
    auto tap=mobile.consume();
    if(!tap.fire||!tap.action||!tap.horn||tap.aim)return 11;
    auto released=mobile.consume();
    if(released.fire||released.action||released.horn)return 12;
    mobile.look(.10,.30);
    auto look=mobile.consume();
    if(std::abs(look.yaw_delta-.10)>1e-6||std::abs(look.pitch_delta-.30)>1e-6)return 13;
    if(mobile.consume().pitch_delta!=0)return 14;
    GroundCollision empty;
    GameplayController controller({{0,0,5},0,false});
    auto initial=controller.camera();
    controller.update(empty,look,.05);
    auto tilted=controller.camera();
    if(tilted.eye[2]<=initial.eye[2]+.5)return 15;
    return 0;
}
