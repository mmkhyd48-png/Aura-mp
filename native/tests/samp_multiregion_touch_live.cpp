#include "aura/gameplay_session.hpp"
#include <chrono>
#include <cmath>
#include <cstring>
#include <iostream>
#include <thread>
int main(int argc,char**argv){
 if(argc!=3&&argc!=4)return 2;
 const std::string host=argc==4?argv[3]:"127.0.0.1";
 if(host!="127.0.0.1"&&host!="10.0.2.2")return 2;
 const std::array<std::array<double,3>,5> stops{{{1910.64,-1395.5,19.5457},{-1951.67,605.585,34.0156},{2046.19,1302.69,9.67188},{119.485,97.1484,1.42969},{1910.64,-1395.5,19.5457}}};
 aura::GameplaySession g(argv[1],stops[0],0,true);g.enable_background_samp();
 if(!g.start_samp({host,static_cast<uint16_t>(std::stoi(argv[2]))},"AuraRegions"))return 3;
 auto step=[&]{g.tick(.05);std::this_thread::sleep_for(std::chrono::milliseconds(50));};
 for(unsigned i=0;i<stops.size();++i){
    bool arrived=false;
    for(int t=0;t<600;++t){
        g.input().reset();step();const auto p=g.player().feet;
        if(!std::strcmp(g.samp_status(),"Playing")&&g.player().grounded&&
           std::hypot(p[0]-stops[i][0],p[1]-stops[i][1])<1.5&&std::abs(p[2]-stops[i][2])<1.2){arrived=true;break;}
    }
    if(!arrived){std::cerr<<"Failed arrival "<<i<<" "<<g.samp_status()<<"\n";return 4;}
    const auto before=g.player().feet;
    bool moved=false;
    for(int t=0;t<150;++t){
        g.input().movement(0,1);step();const auto p=g.player().feet;
        const auto distance=std::hypot(p[0]-before[0],p[1]-before[1]);
        if(g.player().grounded&&distance>.45&&distance<10){moved=true;break;}
    }
    g.input().reset();
    if(!moved){std::cerr<<"Failed local movement "<<i<<"\n";return 5;}
    auto frame=g.frame();std::size_t triangles=0;for(const auto& b:frame.batches)triangles+=b.vertices.size()/24;
    if(triangles<=1209)return 6;
    std::cout<<"Stop "<<i<<" movement and "<<triangles<<" rendered triangles\n"<<std::flush;
    for(int t=0;t<20;++t)step();
 }
 g.disconnect_samp();return 0;
}
