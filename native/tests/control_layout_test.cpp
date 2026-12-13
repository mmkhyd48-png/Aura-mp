#include "aura/control_layout.hpp"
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
    return 0;
}
