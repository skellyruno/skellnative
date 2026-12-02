#include <SkellNative/RefineLag.h>
#include <array>
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace skellnative::spatial;
void check(bool ok,const char* msg){if(!ok){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
 constexpr std::size_t n=1024;constexpr double phasePi=3.14159265358979323846;
 std::array<float,n>a{},b{};unsigned rng=91;
 auto signal=[&](double t){double v=0;for(int k=1;k<=23;++k){const double freq=.0041*k+.000127*k*k;v+=.018*std::sin(2*phasePi*freq*t+.7*k*k);}return v;};
 double worst=0;
 for(double delay:{-61.2,-21.35,-.49,0.,7.63,32.15,61.7}){
  for(std::size_t i=0;i<n;++i){rng=1664525u*rng+1013904223u;a[i]=static_cast<float>(signal(static_cast<double>(i)));b[i]=static_cast<float>(.7*signal(static_cast<double>(i)-delay)+.0005*(static_cast<double>(rng>>8)/8388608.-1.));}
  const auto d=refineLag(a.data(),b.data(),n,64);worst=std::max(worst,std::abs(d.samples-delay));check(d.valid&&std::abs(d.samples-delay)<.1,"fractional delay");
 }
 std::cout<<"maximum signed fractional error "<<worst<<" samples\n";
 for(std::size_t i=0;i<n;++i){a[i]=static_cast<float>(std::sin(2*phasePi*static_cast<double>(i)/20));b[i]=a[i];}
 check(!refineLag(a.data(),b.data(),n,64).valid,"ambiguous periodic input");
 for(std::size_t i=0;i<n;++i){rng=1664525u*rng+1013904223u;a[i]=static_cast<float>(rng>>8)/8388608.f-1.f;rng=1664525u*rng+1013904223u;b[i]=static_cast<float>(rng>>8)/8388608.f-1.f;}
 check(!refineLag(a.data(),b.data(),n,64).valid,"unrelated noise");
 b.fill(0);check(!refineLag(a.data(),b.data(),n,64).valid,"silence");
 a[0]=std::numeric_limits<float>::quiet_NaN();check(!refineLag(a.data(),b.data(),n,64).valid,"nonfinite");
 check(!refineLag(nullptr,b.data(),n,64).valid&&!refineLag(b.data(),b.data(),n,65).valid,"invalid arguments");
}
