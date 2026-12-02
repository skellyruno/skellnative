#include <SkellNative/JointDirection.h>
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace skellnative::spatial;
using namespace skellnative::spatial::direction_detail;
void check(bool ok,const char* msg){if(!ok){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
 constexpr double testPi=3.14159265358979323846;constexpr std::size_t n=1024;
 const DirectionArray geometry{{{0,0,0},{.04,0,0},{0,.04,0},{0,0,.04}}};
 std::array<std::array<float,n>,4> pcm{};const std::array<const float*,4> ptr{{pcm[0].data(),pcm[1].data(),pcm[2].data(),pcm[3].data()}};
 unsigned rng=91;double worst=0;unsigned tested=0;
 const auto signal=[](double t){double v=0.;for(int k=1;k<=23;++k)v+=.018*std::sin(6.283185307179586*.0041*k*t+.000798*k*k*t+.7*k*k);return v;};
 for(double rate:{44100.,48000.,96000.,192000.})for(double az:{-2.9,-.7,1.1,2.9})for(double el:{-1.2,-.3,.4,1.2}){
  const DirectionPoint truth{std::cos(el)*std::cos(az),std::cos(el)*std::sin(az),std::sin(el)};
  for(std::size_t c=0;c<4;++c){const double delay=dot(geometry[c],truth)*rate/343.;for(std::size_t i=0;i<n;++i){rng=1664525u*rng+1013904223u;pcm[c][i]=static_cast<float>(signal(static_cast<double>(i)+delay)+.0003*(static_cast<double>(rng>>8)/8388608.-1.));}}
  const auto q=jointDirection(geometry,ptr,n,rate);if(!q.valid)std::cerr<<rate<<" "<<az<<" "<<el<<"\n";check(q.valid,"joint direction confidence");const double error=std::acos(std::clamp(dot(q.unit,truth),-1.,1.))*180/testPi;worst=std::max(worst,error);check(error<3.,"joint direction error");check(q.similarity>=.65&&q.margin>=.01,"confidence metadata");++tested;
 }
 std::cout<<tested<<" PCM directions, max angular error "<<worst<<" degrees\n";
 for(auto& ch:pcm)for(auto& v:ch){rng=1664525u*rng+1013904223u;v=static_cast<float>(rng>>8)/8388608.f-1.f;}
 check(!jointDirection(geometry,ptr,n,48000.).valid,"unrelated audio");
 pcm={};check(!jointDirection(geometry,ptr,n,48000.).valid,"silence");
 auto flat=geometry;flat[3]={.04,.04,0};check(!jointDirection(flat,ptr,n,48000.).valid,"planar geometry");
 pcm[0][0]=std::numeric_limits<float>::quiet_NaN();check(!jointDirection(geometry,ptr,n,48000.).valid,"nonfinite sample");
 check(!jointDirection(geometry,ptr,4097,48000.).valid&&!jointDirection(geometry,ptr,128,48000.).valid,"invalid length");
 check(!jointDirection(geometry,ptr,n,384000.).valid,"invalid rate");
 auto wide=geometry;wide[3].z=1.;check(!jointDirection(wide,ptr,n,192000.).valid,"unsupported aperture");
}
