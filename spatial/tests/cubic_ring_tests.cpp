#include <SkellNative/CubicRingTap.h>
#include <array>
#include <cstdlib>
#include <iostream>
using namespace skellnative::spatial;
void check(bool x,const char* s){if(!x){std::cerr<<s<<'\n';std::exit(1);}}
int main(){
 constexpr double pi=3.14159265358979323846;
 for(double rate:{44100.,48000.,96000.,192000.}){
  std::array<float,1009> h{};double linear=0,cubic=0;std::size_t w=0;
  const double omega=2*pi*std::min(6000.,rate*.16)/rate;
  for(int i=0;i<12000;++i){
   h[w]=static_cast<float>(std::sin(omega*i));
   const double delay=100.5+25.3*std::sin(i*.0008);
   const auto k=static_cast<std::size_t>(delay);const double t=delay-k;
   const double a=h[(w+h.size()-k)%h.size()],b=h[(w+h.size()-k-1)%h.size()];
   const double y=a+(b-a)*t,z=cubicRingTap(h.data(),h.size(),w,delay),ref=std::sin(omega*(i-delay));
   if(i>1000){linear+=(y-ref)*(y-ref);cubic+=(z-ref)*(z-ref);}
   check(cubicRingTap(h.data(),h.size(),w,0)==h[w],"zero delay");
   check(cubicRingTap(h.data(),h.size(),w,10)==h[(w+h.size()-10)%h.size()],"integer delay");
   check(std::abs(cubicRingTap(h.data(),h.size(),w,.25)-(.75*h[w]+.25*h[(w+h.size()-1)%h.size()]))<1e-7,"subsample causal fallback");
   w=(w+1)%h.size();
  }
  std::cout<<rate<<" linear MSE "<<linear/10999<<" cubic MSE "<<cubic/10999<<" ratio "<<cubic/linear<<'\n';
  check(cubic<linear*.1,"moving fractional delay quality");
 }
 std::array<float,4> h{{0,1,2,3}};
 check(cubicRingTap(h.data(),4,0,100)==3,"clamped longest delay");
 check(cubicRingTap(nullptr,0,0,0)==0,"invalid ring");
 check(cubicRingTap(h.data(),4,4,0)==0,"invalid cursor");
 h[0]=std::numeric_limits<float>::infinity();check(cubicRingTap(h.data(),4,0,0)==0,"nonfinite input");
}
