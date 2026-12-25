#include "aura/gameplay_session.hpp"
#include <chrono>
#include <cstring>
#include <iostream>
#include <thread>

static bool visible_texture(const aura::PreviewScene& frame,const std::string& name) {
    for(const auto& batch:frame.batches)
        if(batch.texture<frame.textures.size() && frame.textures[batch.texture].name==name && !batch.vertices.empty())
            return true;
    return false;
}
int main(int argc,char**argv) {
    if(argc!=3) return 2;
    aura::GameplaySession a(argv[1],{1910.64,-1395.5,19.5457},0,true);
    aura::GameplaySession b(argv[1],{1912.64,-1395.5,19.5457},0,true);
    a.enable_background_samp();b.enable_background_samp();
    auto port=static_cast<uint16_t>(std::stoi(argv[2]));
    if(!a.start_samp({"127.0.0.1",port},"AuraSkinA") || !b.start_samp({"127.0.0.1",port},"AuraSkinB")) return 3;
    for(int i=0;i<300;++i){
        a.tick(.05);b.tick(.05);std::this_thread::sleep_for(std::chrono::milliseconds(50));
        auto ra=a.remote_player_state(b.local_player_id()), rb=b.remote_player_state(a.local_player_id());
        if(!std::strcmp(a.samp_status(),"Playing")&&!std::strcmp(b.samp_status(),"Playing")
            &&ra&&rb&&ra->skin==24&&rb->skin==23&&a.has_stock_character(23)&&a.has_stock_character(24)
            &&b.has_stock_character(23)&&b.has_stock_character(24)) {
            auto af=a.frame(),bf=b.frame();
            const bool bothA=visible_texture(af,"wmybmx")&&visible_texture(af,"wbdyg1");
            const bool bothB=visible_texture(bf,"wmybmx")&&visible_texture(bf,"wbdyg1");
            std::cout<<"Original stock textures visible A="<<bothA<<" B="<<bothB<<"\n";
            if(bothA&&bothB){a.disconnect_samp();b.disconnect_samp();return 0;}
        }
    }
    std::cerr<<"Stock skin acceptance incomplete\n"<<a.diagnostic_log()<<"\n"<<b.diagnostic_log()<<"\n";
    return 4;
}
