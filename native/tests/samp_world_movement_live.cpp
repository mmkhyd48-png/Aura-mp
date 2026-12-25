#include "aura/gameplay_session.hpp"
#include <chrono>
#include <cstring>
#include <iostream>
#include <thread>
int main(int argc,char**argv){
 if(argc!=3)return 2;
 aura::GameplaySession game(argv[1],{1910.64,-1395.5,19.5457},0,true);
 if(!game.start_samp({"127.0.0.1",static_cast<uint16_t>(std::stoi(argv[2]))},"AuraMotion"))return 3;
 for(int i=0;i<600&&std::strcmp(game.samp_status(),"Playing")!=0;i++){
    game.service_samp_network();std::this_thread::sleep_for(std::chrono::milliseconds(20));
 }
 if(std::strcmp(game.samp_status(),"Playing")!=0){std::cout<<"Spawn failed "<<game.samp_status()<<"\n";return 4;}
 bool response=false;
 for(int i=0;i<80;i++){
    if(auto dialog=game.take_samp_dialog()){response=game.send_samp_dialog_response({dialog->id,1,-1,""});}
    game.input().movement(0,1);
    game.tick(.05);
    if(std::strcmp(game.samp_status(),"Playing")!=0)return 5;
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
 }
 game.input().reset();game.disconnect_samp();
 std::cout<<"Actual native session spawned, animated walking ticked, dialog response="<<response<<"\n";
 return response?0:6;
}
