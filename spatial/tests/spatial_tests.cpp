#include <SkellNative/Spatial.h>
#include <cstdint>
#include <iostream>
#include <limits>
#include <cstdlib>
using namespace skellnative::spatial;
void check(bool condition,const char* name){if(!condition){std::cerr<<name<<'\n';std::exit(1);}}
int main(){
    std::array<float,1024> a{},b{},c{};
    std::uint32_t rng=1;
    for(auto& v:a){rng=1664525u*rng+1013904223u;v=static_cast<float>(rng>>8)/8388608.0f-1.0f;}
    for(std::size_t i=7;i<a.size();++i)b[i]=a[i-7];
    auto lag=estimateLag(a.data(),b.data(),a.size(),16);
    check(lag.valid&&std::abs(lag.samples-7)<0.02,"positive lag");
    lag=estimateLag(b.data(),a.data(),a.size(),16);
    check(lag.valid&&std::abs(lag.samples+7)<0.02,"negative lag");
    check(!estimateLag(a.data(),c.data(),a.size(),16).valid,"silence");
    check(!estimateLag(a.data(),b.data(),a.size(),65).valid,"bounds");
    auto stats=stereo(a.data(),a.data(),a.size());
    check(std::abs(stats.correlation-1)<1e-12&&stats.sidePower==0,"mono");
    for(std::size_t i=0;i<a.size();++i)c[i]=-a[i];
    stats=stereo(a.data(),c.data(),a.size());
    check(std::abs(stats.correlation+1)<1e-12&&stats.midPower==0,"anti phase");
    c[0]=std::numeric_limits<float>::infinity();
    check(std::isfinite(stereo(a.data(),c.data(),a.size()).correlation),"nonfinite");
    FractionalDelay d;
    check(d.process(1,2.5)==0&&d.process(0,2.5)==0&&d.process(0,2.5)==0.5f&&d.process(0,2.5)==0.5f,"fractional impulse");
    d.reset();check(d.process(0.25f,0)==0.25f,"zero delay");
    const std::array<Point,4> p{{{0,0},{.04,0},{0,.04},{.04,.04}}};
    for(double rate:{44100.,48000.,96000.,192000.}){
        for(double az:{-2.4,-0.8,0.0,0.8,2.4}){
            std::array<double,4> t{};
            for(std::size_t i=0;i<4;++i)t[i]=-(p[i].x*std::cos(az)+p[i].y*std::sin(az))*.8*rate/343;
            auto dir=planarDirection(p,t,rate);
            check(dir.valid&&std::abs(dir.azimuth-az)<1e-10&&std::abs(dir.elevation-std::acos(.8))<1e-10,"geometry");
            t[3]+=12;check(!planarDirection(p,t,rate).valid,"inconsistent geometry");
        }
    }
    check(!planarDirection({}, {},48000).valid,"degenerate geometry");
    std::cout<<"Spatial regression checks passed (20 direction cases).\n";
}
