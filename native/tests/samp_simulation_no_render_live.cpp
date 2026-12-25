#include "aura/gameplay_session.hpp"
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <iostream>
#include <mutex>
#include <thread>
int main(int argc,char**argv){
 if(argc!=3)return 2;
 aura::GameplaySession game(argv[1],{1910.64,-1395.5,19.5457},0,true);
 game.enable_background_samp();game.input().retain_unconsumed_motion(true);
 if(!game.start_samp({"127.0.0.1",static_cast<uint16_t>(std::stoi(argv[2]))},"AuraNoRender"))return 3;
 std::atomic<bool> stop{false},playing{false};
 std::mutex lock;
 std::thread simulation([&]{
    auto last=std::chrono::steady_clock::now();
    while(!stop){
        {
            std::lock_guard<std::mutex> guard(lock);
            const auto now=std::chrono::steady_clock::now();
            const auto elapsed=std::clamp(std::chrono::duration<double>(now-last).count(),0.0,0.1);
            last=now;game.tick(elapsed);
            if(auto dialog=game.take_samp_dialog())game.send_samp_dialog_response({dialog->id,1,-1,""});
            playing=!std::strcmp(game.samp_status(),"Playing");
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
 });
 for(int i=0;i<300&&!playing;++i)std::this_thread::sleep_for(std::chrono::milliseconds(30));
 std::array<double,3> start{};{std::lock_guard<std::mutex> guard(lock);start=game.player().feet;}
 const bool joined=playing;
 // No frame() calls or renderer here: only independently running simulation
 // processes input, reliable networking, and the authoritative world.
 game.input().movement(0,1);
 std::this_thread::sleep_for(std::chrono::milliseconds(1600));
 game.input().movement(0,0);
 std::this_thread::sleep_for(std::chrono::milliseconds(250));
 std::array<double,3> end{};{std::lock_guard<std::mutex> guard(lock);end=game.player().feet;}
 const double distance=std::hypot(end[0]-start[0],end[1]-start[1]);
 const bool connected=playing;
 stop=true;simulation.join();
 game.disconnect_samp();
 std::cout<<"Simulation remained active without any render calls: joined="<<joined
          <<", movement="<<distance<<", connected="<<connected<<"\n";
 return joined&&connected&&distance>1?0:4;
}
