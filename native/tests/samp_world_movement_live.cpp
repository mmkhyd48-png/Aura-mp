#include "aura/gameplay_session.hpp"
#include <chrono>
#include <cstring>
#include <iostream>
#include <thread>
int main(int argc,char**argv){
 if(argc!=3&&argc!=4)return 2;
 aura::GameplaySession game(argv[1],{1910.64,-1395.5,19.5457},0,true);
 game.enable_background_samp();
 const std::string host=argc==4?argv[3]:"127.0.0.1";
 if(host!="127.0.0.1"&&host!="10.0.2.2")return 2; // Local emulator/host only.
 if(!game.start_samp({host,static_cast<uint16_t>(std::stoi(argv[2]))},"AuraMotion"))return 3;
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
 game.input().reset();
 const auto animated=game.diagnostic_log().find("original animated character loaded")!=std::string::npos;
 auto frame=game.frame();std::size_t tris=0;for(const auto& b:frame.batches)tris+=b.vertices.size()/24;
 std::cout<<"Original animation loaded="<<animated<<", frame triangles="<<tris<<"\n";
 game.disconnect_samp();
 std::cout<<"Actual native session spawned, animated walking ticked, dialog response="<<response<<"\n";
 return response&&animated&&tris>1209?0:6;
}
