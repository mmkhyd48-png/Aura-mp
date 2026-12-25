#include "aura/gameplay_session.hpp"
#include <iostream>
static bool has(const aura::PreviewScene& f,const std::string& n){
 for(const auto& b:f.batches)if(b.texture<f.textures.size()&&f.textures[b.texture].name==n&&!b.vertices.empty())return true;
 return false;
}
int main(int argc,char**argv){
 if(argc!=3)return 2;
 aura::GameplaySession game(argv[1],{1910.64,-1395.5,19.5457},0,true);
 if(!game.load_cached_character(30001,argv[2])||!game.load_cached_character(30002,argv[2]))return 3;
 aura::SampPlayerSpawn a,b;a.player_id=1;a.position={1911.64,-1395.5,19.5457};a.skin=7;a.custom_skin=30001;
 b.player_id=2;b.position={1912.64,-1395.5,19.5457};b.skin=7;b.custom_skin=30002;
 game.apply_remote_player(a);game.apply_remote_player(b);
 const auto f=game.frame();
 const bool one=has(f,"wmybmx"),two=has(f,"wbdyg1"),base=has(f,"male01");
 std::cout<<"Private cached custom model 30001="<<one<<" 30002="<<two<<" default retained="<<base<<"\n";
 return one&&two&&base?0:4;
}
