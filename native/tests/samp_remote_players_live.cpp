#include "aura/gameplay_session.hpp"
#include <chrono>
#include <cmath>
#include <cstring>
#include <iostream>
#include <thread>
int main(int argc,char**argv) {
    if (argc!=3&&argc!=4) return 2;
    const std::string host=argc==4?argv[3]:"127.0.0.1";
    if(host!="127.0.0.1"&&host!="10.0.2.2") return 2;
    aura::GameplaySession a(argv[1],{1910.64,-1395.5,19.5457},0,true);
    aura::GameplaySession b(argv[1],{1910.64,-1395.5,19.5457},0,true);
    a.enable_background_samp(); b.enable_background_samp();
    auto port=static_cast<uint16_t>(std::stoi(argv[2]));
    if (!a.start_samp({host,port},"AuraWalker") ||
        !b.start_samp({host,port},"AuraObserver")) return 3;
    auto step=[&]{
        if (auto d=a.take_samp_dialog()) a.send_samp_dialog_response({d->id,1,-1,""});
        if (auto d=b.take_samp_dialog()) b.send_samp_dialog_response({d->id,1,-1,""});
        a.tick(.05); b.tick(.05);
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    };
    for(int i=0;i<300;++i){
        step();
        if(!std::strcmp(a.samp_status(),"Playing")&&!std::strcmp(b.samp_status(),"Playing") &&
            a.remote_player_state(b.local_player_id())&&b.remote_player_state(a.local_player_id())) break;
    }
    auto before=b.remote_player_state(a.local_player_id());
    if(!before || !a.remote_player_state(b.local_player_id()) ||
        std::strcmp(a.samp_status(),"Playing") || std::strcmp(b.samp_status(),"Playing")) {
        std::cerr<<"stream in failed "<<a.samp_status()<<" "<<b.samp_status()<<"\n";return 4;
    }
    bool walking=false;
    for(int i=0;i<70;++i) {
        a.input().movement(0,1); step();
        const auto observed=b.remote_player_state(a.local_player_id());
        walking |= observed && observed->locomotion()==aura::Locomotion::walk;
    }
    a.input().reset();
    auto after=b.remote_player_state(a.local_player_id());
    if(!after) return 5;
    const auto distance=std::hypot(after->position[0]-before->position[0],after->position[1]-before->position[1]);
    for(int i=0;i<40;++i) step();
    const auto idle=b.remote_player_state(a.local_player_id());
    auto frame=b.frame();std::size_t tris=0;for(const auto& batch:frame.batches)tris+=batch.vertices.size()/24;
    std::cout<<"Two actual local players streamed, observed position delta="<<distance
             <<", walking="<<walking<<", idle="<<(idle&&idle->locomotion()==aura::Locomotion::idle)
             <<", observer frame triangles="<<tris<<"\n";
    const auto walker_id=a.local_player_id();
    a.disconnect_samp();
    bool removed=false;
    for(int i=0;i<100;++i){
        b.tick(.05);std::this_thread::sleep_for(std::chrono::milliseconds(50));
        if(!b.remote_player_state(walker_id)){removed=true;break;}
    }
    b.disconnect_samp();
    std::cout<<"Remote player removed after disconnect="<<removed<<"\n";
    return distance>1 && walking && idle && idle->locomotion()==aura::Locomotion::idle && removed && tris>2418 ? 0:6;
}
