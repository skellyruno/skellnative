#include <SkellNative/RobustDirection.h>
#include <cstdlib>
#include <iostream>
using namespace skellnative::spatial;
using namespace skellnative::spatial::direction_detail;
void check(bool ok,const char* msg){if(!ok){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
 const DirectionArray array{{{0,0,0},{.04,0,0},{0,.04,0},{0,0,.04}}};
 double worst=0;unsigned cases=0;
 for(double rate:{44100.,48000.,96000.,192000.})for(double az:{-2.9,-1.,0.,1.1,3.})for(double el:{-1.1,-.4,.2,1.2}){
  const DirectionPoint truth{std::cos(el)*std::cos(az),std::cos(el)*std::sin(az),std::sin(el)};DirectionPairs d{};
  for(std::size_t k=0;k<6;++k){auto ids=directionPairs[k];d[k]={dot(subtract(array[ids[0]],array[ids[1]]),truth)*rate/343.,true};}
  for(std::size_t bad=0;bad<6;++bad){auto corrupted=d;for(std::size_t k=0;k<6;++k)corrupted[k].samples+=.025*std::sin(static_cast<double>(k)+az);corrupted[bad].samples+=1.2;
    auto result=robustDirection(array,corrupted,rate);check(result.valid&&result.inliers>=5,"single bad pair");const double error=std::acos(std::clamp(dot(result.unit,truth),-1.,1.));worst=std::max(worst,error);check(error<.035,"angular error");++cases;}
  auto missing=d;missing[0].valid=false;missing[3].valid=false;check(robustDirection(array,missing,rate).valid,"two missing pairs");
  for(auto& x:missing){x.valid=false;}
  check(!robustDirection(array,missing,rate).valid,"insufficient observations");
  auto flat=array;flat[3]={.04,.04,0};check(!robustDirection(flat,d,rate).valid,"planar ambiguity");
 }
 // Exercise actual pair estimation rather than supplying ideal delays.
 constexpr std::size_t n=1024;
 std::array<std::array<float,n>,4> pcm{};
 const DirectionPoint truth{.36,-.48,.8};
 const auto signal=[](double t){double v=0.;for(int k=1;k<=23;++k)v+=.018*std::sin(6.283185307179586*.0041*k*t+.000798*k*k*t+.7*k*k);return v;};
 for(std::size_t c=0;c<4;++c){const double shift=dot(array[c],truth)*48000./343.;for(std::size_t i=0;i<n;++i)pcm[c][i]=static_cast<float>(signal(static_cast<double>(i)+shift));}
 const std::array<const float*,4> ptr{{pcm[0].data(),pcm[1].data(),pcm[2].data(),pcm[3].data()}};
 auto measured=locateDirection(array,ptr,n,48000.);
 check(measured.valid&&std::acos(std::clamp(dot(measured.unit,truth),-1.,1.))<.02,"PCM angular localization");
 unsigned rng=91;
 for(auto& ch:pcm)for(auto& x:ch){rng=1664525u*rng+1013904223u;x=static_cast<float>(rng>>8)/8388608.f-1.f;}
 check(!locateDirection(array,ptr,n,48000.).valid,"unrelated PCM rejection");
 std::cout<<cases<<" outlier cases, worst angular error degrees "<<worst*180/3.14159265358979323846<<'\n';
}
