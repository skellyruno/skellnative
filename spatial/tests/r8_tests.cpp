#include <SkellNative/SpatialR8.h>
#include <SkellNative/SpatialR7.h>
#include <cstdlib>
#include <iostream>
using namespace skellnative::spatial;
void check(bool b,const char* msg){if(!b){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
 const Array4 p{{{0,0},{.04,0},{0,.04},{.04,.04}}};
 for(double rate:{48000.,96000.,192000.}){
  SpatialR7<> ref;SpatialR8<> opt;
  check(ref.prepare(p,0.,0.,rate)&&opt.prepare(p,0.,0.,rate),"prepare");
  double maxError=0,energy=0;unsigned rng=0x7349u;
  for(int i=0;i<65536;++i){
   if(i==16000||i==48000){const bool wide=i==16000;ref.broadband(wide);opt.broadband(wide);}
   if(i%1024==0){const double az=.3*std::sin(i*.00005);ref.target(az,0);opt.target(az,0);}
   std::array<float,4>x{};for(auto& v:x){rng=1664525u*rng+1013904223u;v=static_cast<float>(rng>>8)/8388608.f-1.f;}
   const auto y=ref.process(x),z=opt.process(x);
   check(std::isfinite(z),"finite output");if(i<256)check(z==0,"latency");
   maxError=std::max(maxError,std::abs(static_cast<double>(y)-z));energy+=static_cast<double>(z)*z;
  }
  std::cout<<"rate "<<rate<<" max delta "<<maxError<<" energy "<<energy<<'\n';
  check(maxError<2e-6&&energy>10,"reference equivalence under moving steering and broadband toggles");
 }
 // No adaptive spatial bins at a sufficiently wide array: exact reference delay.
 SpatialR8<> ref;const Array4 wide{{{0,0},{1,0},{0,1},{1,1}}};
 check(ref.prepare(wide,0,0,192000),"wide array");
 for(int i=0;i<4096;++i){float x=static_cast<float>(.8*std::sin(i*.73));float y=ref.process({x,0,0,0});double expected=i<256?0:.8*std::sin((i-256)*.73);check(std::abs(y-expected)<1e-6,"reference latency reconstruction");}
}
