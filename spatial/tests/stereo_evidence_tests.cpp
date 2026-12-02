#include <SkellNative/StereoEvidence.h>
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace skellnative::spatial;
void check(bool ok,const char* msg){if(!ok){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
 for(double rate:{44100.,48000.,96000.,192000.}){
  StereoEvidence<4> e;e.prepare(rate,256);float mono=1,anti=1,pan=1,diffuse=1;
  const int frames=static_cast<int>(rate/256);
  for(int i=0;i<frames;++i){
   const auto a=std::polar(1.f,static_cast<float>(i*.23));
   mono=e.update(0,a,a);anti=e.update(1,a,-a);pan=e.update(2,a,{});
   diffuse=e.update(3,a,a*std::polar(1.f,static_cast<float>(i*1.5707963267948966)));
   check(mono>=.5f&&mono<=1.f&&diffuse>=.5f&&diffuse<=1.f,"bounded cue");
  }
  std::cout<<rate<<" coherent/antiphase/panned/diffuse "<<mono<<' '<<anti<<' '<<pan<<' '<<diffuse<<'\n';
  check(mono<.51f&&anti<.51f&&pan<.51f&&diffuse>.98f,"covariance classification");
  check(e.update(4,{1,0},{1,0})==1.f,"bounds");
  check(e.update(0,{std::numeric_limits<float>::quiet_NaN(),0},{})==1.f,"nonfinite");
  e.reset();check(e.update(0,{},{})==1.f,"reset and silence");
 }
}
