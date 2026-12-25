// Optional local-only network acceptance test for a separately prepared,
// authorized game directory and local open.mp server. Never bundled with CTest.
#include "aura/gameplay_session.hpp"
#include <chrono>
#include <cstring>
#include <iostream>
#include <thread>
int main(int argc,char**argv) {
    if(argc!=3&&argc!=4){std::cerr<<"Usage: samp_network_pump_live <private game directory> <local port> [--background]\n";return 2;}
    const bool background=argc==4&&std::strcmp(argv[3],"--background")==0;
    if(argc==4&&!background)return 2;
    const int port=std::stoi(argv[2]);
    if(port<1||port>65535)return 2;
    aura::GameplaySession game(argv[1],{1910.64,-1395.5,19.5457},0,true);
    if(background)game.enable_background_samp();
    if(!game.start_samp({"127.0.0.1",static_cast<std::uint16_t>(port)},"AuraPump"))return 3;
    using clock=std::chrono::steady_clock;
    auto deadline=clock::now()+std::chrono::seconds(30);
    while(clock::now()<deadline&&std::strcmp(game.samp_status(),"Playing")!=0){
        game.service_samp_network();
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    if(std::strcmp(game.samp_status(),"Playing")!=0){
        std::cout<<"Spawn failed: "<<game.samp_status()<<"\n";return 4;
    }
    std::cout<<"Spawned while only the network service ran (no render/tick)\n";
    bool got_chat=false,got_dialog=false;
    if(background) {
        // Deliberately starve the entire gameplay/render thread for longer
        // than the server timeout. Only the transport worker may run.
        std::this_thread::sleep_for(std::chrono::seconds(25));
        game.service_samp_network();
        if(std::strcmp(game.samp_status(),"Playing")!=0) {
            std::cout<<"Lost background session: "<<game.samp_status()<<"\n";return 7;
        }
        std::cout<<"Transport stayed connected during 25 seconds with no gameplay or frame calls\n";
    }
    // A slow software renderer previously let the server's ten-second
    // timeout expire. Keep only the network service running for longer.
    deadline=clock::now()+std::chrono::seconds(15);
    while(clock::now()<deadline){
        game.service_samp_network();
        if(!game.take_samp_chat().empty())got_chat=true;
        if(game.take_samp_dialog())got_dialog=true;
        if(std::strcmp(game.samp_status(),"Playing")!=0){
            std::cout<<"Lost session: "<<game.samp_status()<<"\n";return 5;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    std::cout<<"Still playing after 15 seconds without rendering; chat="<<got_chat
             <<" dialog="<<got_dialog<<"\n";
    game.disconnect_samp();
    return got_chat&&got_dialog?0:6;
}
