#include <SkellNative/SpatialRobust.h>
#include <chrono>
#include <cstdlib>
#include <iostream>
using namespace skellnative::spatial;
void check(bool x,const char* msg){if(!x){std::cerr<<msg<<'\n';std::exit(1);}}
const Array4 testArray{{{0,0},{.04,0},{0,.04},{.04,.04}}};
void tones(double frequency, double phase, bool wide){
 MovingSpatial<> f,g;RobustSpatial<> h;check(f.prepare(testArray,0,0,48000)&&g.prepare(testArray,0,0,48000)&&h.prepare(testArray,0,0,48000),"prepare");f.adaptive(false);h.broadband(wide);
 auto a=steering(testArray,0,0,frequency),b=steering(testArray,pi/2,0,frequency+(wide?137.:phase==0?0.:37.));double ef=0,eg=0,eh=0;
 for(int i=0;i<96000;++i){std::array<float,4>x{};double ph=2*pi*frequency*i/48000,mod=.55+.45*std::sin(2*pi*3*i/48000);for(std::size_t c=0;c<4;++c)x[c]=static_cast<float>((a[c]*std::polar(.15,ph)).real()+(b[c]*std::polar(.25*mod,ph+2*pi*(wide?137.:phase==0?0.:37.)*i/48000+.7)).real());double y=f.process(x),z=g.process(x),w=h.process(x),ref=.15*std::cos(2*pi*frequency*(i-256)/48000);if(i>48000){ef+=(y-ref)*(y-ref);eg+=(z-ref)*(z-ref);eh+=(w-ref)*(w-ref);}}
 std::cout<<"tone "<<frequency<<" phase "<<phase<<" R5 gain "<<10*std::log10(ef/eg)<<" R6 gain "<<10*std::log10(ef/eh)<<" R6/R5 "<<10*std::log10(eg/eh)<<std::endl;
 if(phase==0&&!wide)check(eh<=ef*1.01,"coherent fallback");
 if(phase!=0&&!wide)check(eh<ef*.6,"independent interference");
 if(wide)check(eh<ef,"known-target high band");
}
int main(){tones(1500,0,false);tones(1500,1,false);tones(6000,1,true);
 RobustSpatial<> g;check(g.prepare(testArray,3,0,48000),"moving prepare");double err=0;unsigned n=0;
 for(int i=0;i<48000;++i){double az=wrap(3+.6*i/48000.);if(i%128==0)check(g.target(az,0),"target");auto t=steering(testArray,az,0,1500);std::array<float,4>x{};for(std::size_t c=0;c<4;++c)x[c]=static_cast<float>((t[c]*std::polar(.2,2*pi*1500*i/48000)).real());double y=g.process(x);if(i>2048){double ref=.2*std::cos(2*pi*1500*(i-256)/48000);err+=(y-ref)*(y-ref);++n;}}
 std::cout<<"moving RMSE "<<std::sqrt(err/n)<<std::endl;check(err/n<.0001,"moving target");
}
