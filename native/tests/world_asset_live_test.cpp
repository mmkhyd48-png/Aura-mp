#include "aura/gameplay_files.hpp"
#include <iostream>
#include <fstream>
#include <chrono>
#include <array>
#include <algorithm>
#include <cmath>
#include <sstream>
std::vector<uint8_t> read(std::string p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char**argv){
 if(argc!=3){std::cerr<<"Usage: world_asset_live_test <private converted directory> <original map.zon>\n";return 2;}
 std::string root=argv[1];auto ide=read(root+"/section.ide"),ipl=read(root+"/section.ipl");
 auto doc=aura::read_world_document({(char*)ide.data(),ide.size()},{ipl.data(),ipl.size()});
 struct Zone{int id;double x0,y0,x1,y1;};
 std::ifstream z(argv[2]);std::vector<Zone> zones;std::string line;
 while(std::getline(z,line)) {
  std::replace(line.begin(),line.end(),',',' ');
  std::istringstream fields(line);std::string name;int type;double z0,z1;Zone a{};
  if(fields>>name>>type>>a.x0>>a.y0>>z0>>a.x1>>a.y1>>z1>>a.id) {
   if(a.id>=1&&a.id<=3&&std::isfinite(a.x0)&&std::isfinite(a.x1)&&
      std::isfinite(a.y0)&&std::isfinite(a.y1)&&a.x0<=a.x1&&a.y0<=a.y1) zones.push_back(a);
  }
 }
 if(zones.empty())throw std::runtime_error("missing original map.zon city regions");
 auto city=[&](const aura::WorldObject&o){auto p=o.world[3];for(auto &z:zones)if(p[0]>=z.x0&&p[0]<=z.x1&&p[1]>=z.y0&&p[1]<=z.y1)return z.id;return 0;};
 std::array<std::size_t,4> counts{};for(auto&o:doc.objects)++counts[city(o)];
 const char*names[]={"countryside/desert","Los Santos","San Fierro","Las Venturas"};
 for(int i=0;i<4;++i)std::cout<<names[i]<<": "<<counts[i]<<" original placements\n";
 auto collision=read(root+"/section.col");
 aura::CollisionLibrary collision_index;collision_index.add({collision.data(),collision.size()});
 auto game=aura::GameplayFiles::discover(root,{622.5625,-1196.078125,30.3},0);
 auto &w=game->world();int passed=0;
 std::array<std::array<double,2>,4> centers{{{0,0},{1900,-1500},{-1950,650},{2025,1350}}};
 for(int region=0;region<=3;++region){
  std::vector<const aura::WorldObject*> candidates;
  for(auto&o:doc.objects)if(city(o)==region&&o.interior==0&&
     (o.model.find("road")!=std::string::npos||o.model.find("ground")!=std::string::npos||o.model.find("street")!=std::string::npos))candidates.push_back(&o);
  auto dist=[&](const aura::WorldObject*o){return std::hypot(o->world[3][0]-centers[region][0],o->world[3][1]-centers[region][1]);};
  std::sort(candidates.begin(),candidates.end(),[&](auto a,auto b){return dist(a)<dist(b);});
  bool success=false;
  for(size_t i=0;i<std::min<std::size_t>(candidates.size(),35)&&!success;++i){
   auto pos=candidates[i]->world[3];
   if(const auto* rec=collision_index.find_for(*candidates[i]))
       pos=aura::rw::transform_point(candidates[i]->world,rec->center);
   auto neighborhood=collision_index.build_window(doc.objects,pos,0,180);
   bool ground_found=false;
   for(double dx:{0.,5.,-5.,15.,-15.,30.,-30.}) {
    for(double dy:{0.,5.,-5.,15.,-15.,30.,-30.}) {
     const auto hit=neighborhood.trace(pos[0]+dx,pos[1]+dy,pos[2]+100,pos[2]-100);
     if(hit&&hit->normal[2]>=.65&&hit->height>=0&&hit->height<500) {
      pos={pos[0]+dx,pos[1]+dy,hit->height};ground_found=true;break;
     }
    }
    if(ground_found)break;
   }
   if(!ground_found||!w.spawn_local_player(pos,0))continue;
   auto spawn=w.walker().feet;
   for(auto dir:{std::array<double,2>{1,0},{-1,0},{0,1},{0,-1}}){
    if(!w.spawn_local_player(pos,0))continue;
    aura::GameplayInput input{};input.strafe=dir[0];input.forward=dir[1];
    for(int step=0;step<20;++step)w.update(input,0.05);
    auto end=w.walker().feet;double walked=std::hypot(end[0]-spawn[0],end[1]-spawn[1]);
    if(w.walker().grounded&&walked>1.0){
     auto frame=w.frame();size_t tris=0;for(auto&b:frame.batches)tris+=b.vertices.size()/24;
     if(!tris)continue;
     ++passed;success=true;std::cout<<names[region]<<" PASS spawn "<<spawn[0]<<","<<spawn[1]<<","<<spawn[2]<<"; walked "<<walked<<" metres, "<<w.resident_count()<<" residents, "<<tris<<" preview triangles"<<std::endl;
     break;
    }
   }
  }
  if(!success)std::cout<<names[region]<<" FAIL no walkable road sample"<<std::endl;
 }
 return passed==4?0:1;
}
