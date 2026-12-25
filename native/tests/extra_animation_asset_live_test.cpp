#include "aura/gameplay_files.hpp"
#include <iostream>
static double height(const aura::rw::Mesh& m){
 double lo=1e9,hi=-1e9;
 for(const auto& v:m.vertices){ lo=std::min(lo,double(v.position[2]));hi=std::max(hi,double(v.position[2])); }
 return hi-lo;
}
int main(int argc,char**argv){
 if(argc!=2)return 2;
 const std::string folder=argv[1];
 auto asset=aura::GameplayFiles::read_animated_asset(folder+"/male01.dff",folder+"/male01.txd",folder+"/locomotion.ifp",{});
 if(!asset.first.has_seated_action(true)||!asset.first.has_seated_action(false))return 5;
 const auto idle=asset.first.sample_state(aura::Locomotion::idle,.2);
 const auto seated=asset.first.sample_action(aura::AnimatedCharacter::Action::driver,.2);
 const auto swim=asset.first.sample_state(aura::Locomotion::swimming,.2);
 const auto h=height(idle),seat=height(seated),water=height(swim);
 std::cout<<"Original idle height="<<h<<" seated alternative="<<seat<<" swimming alternative="<<water<<"\n";
 if(idle.triangles.empty()||seated.triangles.size()!=idle.triangles.size()||swim.triangles.size()!=idle.triangles.size())return 3;
 // The original seated clip actually lowers the pose, and swimming changes
 // the pose rather than silently falling back to idle.
 return h>1.5&&seat>0.5&&seat<h-.3&&water>0.3&&water<h-.2?0:4;
}
