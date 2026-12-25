#include "aura/gameplay_session.hpp"
#include <chrono>
#include <iostream>
#include <cstring>
#include <thread>
#include <cmath>
int main(int argc,char**argv){
 if(argc!=3&&argc!=4)return 2;
 const std::string host=argc==4?argv[3]:"127.0.0.1";
 if(host!="127.0.0.1"&&host!="10.0.2.2")return 2;
 int passed=0;
 struct City{const char* name;std::array<double,3> pos;};
 for(const City c: {City{"AuraLS",{1892.37,-1515.5,7.59404}},City{"AuraSF",{-1951.67,605.585,34.0156}},City{"AuraLV",{2046.19,1302.69,9.67188}},City{"AuraCounty",{119.485,97.1484,1.42969}}}){
  aura::GameplaySession game(argv[1],{1910.64,-1395.5,19.5457},0,true);
  game.enable_background_samp();
  if(!game.start_samp({host,static_cast<uint16_t>(std::stoi(argv[2]))},c.name))return 3;
  bool ok=false;
  for(int i=0;i<600;++i){game.service_samp_network();auto p=game.player();if(!std::strcmp(game.samp_status(),"Playing")&&std::hypot(p.feet[0]-c.pos[0],p.feet[1]-c.pos[1])<2){ok=true;break;}std::this_thread::sleep_for(std::chrono::milliseconds(20));}
  if(!ok){auto p=game.player().feet;std::cout<<c.name<<" FAIL "<<game.samp_status()<<" position "<<p[0]<<","<<p[1]<<"\n";continue;}
  for(int i=0;i<12;++i){ game.tick(.05);std::this_thread::sleep_for(std::chrono::milliseconds(10));}
  auto frame=game.frame();size_t tris=0;for(auto& b:frame.batches)tris+=b.vertices.size()/24;
  auto p=game.player();std::cout<<c.name<<" "<<game.samp_status()<<" "<<p.feet[0]<<","<<p.feet[1]<<","<<p.feet[2]<<" grounded="<<p.grounded<<" triangles="<<tris<<"\n";
  if(p.grounded&&tris>1209)++passed;
  game.disconnect_samp();
 }
 return passed==4?0:4;
}
