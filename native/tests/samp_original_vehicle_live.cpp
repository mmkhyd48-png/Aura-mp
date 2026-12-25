#include "aura/gameplay_session.hpp"
#include <chrono>
#include <iostream>
#include <cstring>
#include <thread>
int main(int argc,char**argv){
 if(argc!=3&&argc!=4)return 2;
 const std::string host=argc==4?argv[3]:"127.0.0.1";
 if(host!="127.0.0.1"&&host!="10.0.2.2")return 2;
 aura::GameplaySession game(argv[1],{1910.64,-1395.5,19.5457},0,true);
 game.enable_background_samp();
 if(!game.start_samp({host,static_cast<uint16_t>(std::stoi(argv[2]))},"AuraCar"))return 3;
 for(int i=0;i<500&&!game.driving();++i){game.tick(.02);std::this_thread::sleep_for(std::chrono::milliseconds(20));}
 if(!game.driving()){std::cout<<"Not driving "<<game.samp_status()<<"\n";return 4;}
 auto frame=game.frame();size_t tris=0;for(auto& b:frame.batches)tris+=b.vertices.size()/24;
 for(int i=0;i<80;++i){game.input().stance(true,false);game.tick(.05);std::this_thread::sleep_for(std::chrono::milliseconds(50));}
 std::cout<<"Original vehicle live render triangles "<<tris<<" driving="<<game.driving()<<" status="<<game.samp_status()<<"\n";
 return game.driving()&&!std::strcmp(game.samp_status(),"Playing")?0:5;
}
