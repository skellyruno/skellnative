#include <SkellNative/SpatialR7.h>
#include <SkellNative/SpatialRobust.h>
#include <chrono>
#include <iostream>
#include <cstdlib>
using namespace skellnative::spatial;
template<class Engine> void run(const char* label,double rate,int seconds){
 const Array4 p{{{0,0},{.04,0},{0,.04},{.04,.04}}}; std::array<Engine,4> engines{};for(auto& e:engines)if(!e.prepare(p,0,0,rate))std::exit(2);
 unsigned rng=19,miss=0;double sum=0,peak=0,checksum=0;const int blocks=static_cast<int>(rate*seconds/128);std::array<std::array<float,4>,128> block{};
 for(int j=0;j<blocks;++j){for(auto& x:block)for(auto& z:x){rng=1664525u*rng+1013904223u;z=static_cast<float>(rng>>8)/8388608.f-1.f;}
 const auto start=std::chrono::steady_clock::now();for(const auto& x:block)for(auto& e:engines){const float v=e.process(x);if(!std::isfinite(v))std::exit(3);checksum+=v;}
 const double d=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();sum+=d;peak=std::max(peak,d);if(d>128/rate)++miss;}
 std::cout<<label<<" rate="<<rate<<" blocks="<<blocks<<" mean_us="<<sum*1e6/blocks<<" max_us="<<peak*1e6<<" misses="<<miss<<" checksum="<<checksum<<std::endl;
}
int main(int argc,char** argv){const int seconds=argc>1?std::atoi(argv[1]):60;if(seconds<1||seconds>600)return 1;for(double rate:{48000.,96000.,192000.}){run<RobustSpatial<>>("R6",rate,seconds);run<SpatialR7<>>("R7",rate,seconds);}}
