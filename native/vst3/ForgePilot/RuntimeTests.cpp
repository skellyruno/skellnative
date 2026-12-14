#include "ForgePilotRuntime.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <limits>
extern bool audio;
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"fail %d\n",__LINE__);std::abort();}}while(false)
template<class T> void run(double rate,unsigned block){
  skellnative::ForgePilotRuntime g; CHECK(g.prepare(rate,block));
  std::vector<T> l(block),r(block),a(block),b(block);const T* in[]{l.data(),r.data()};T* out[]{a.data(),b.data()};
  double z=0,coef=-std::expm1(-6.283185307179586*std::min(3500.,rate*.49)/rate),gain=std::pow(10.,-6./20.);
  std::uint64_t mask=0;
  for(unsigned k=0;k<16;++k){
    for(unsigned i=0;i<block;++i)l[i]=T(.5*std::sin((k*block+i)*.19));
    if(k==1)l[0]=std::numeric_limits<T>::quiet_NaN();
    audio=true; CHECK(g.process(k>=8?nullptr:in,out,block,k>=8?3:2,mask));audio=false;
    CHECK(mask&2);
    for(unsigned i=0;i<block;++i){double x=k>=8||!std::isfinite(l[i])?0:double(l[i]);z+=coef*(x*gain-z);if(std::abs(z)<1e-30)z=0;const T expected=T(std::tanh(z*1.7)/std::tanh(1.7));CHECK(std::abs(double(expected)-a[i])<1e-6);CHECK(b[i]==T(0));}
  }
  std::fill(a.begin(),a.end(),T(42));std::fill(b.begin(),b.end(),T(42));
  const T* bad[]{l.data(),nullptr}; CHECK(!g.process(bad,out,block,0,mask));CHECK(a[0]==42&&b[0]==42);
  CHECK(!g.prepare(999.,block)); CHECK(!g.prepare(2000001.,block)); CHECK(!g.prepare(rate,0)); CHECK(g.ready());g.release();CHECK(!g.ready());
}
int main(){for(double rate:{1000.,1234.568,44100.,48000.,96000.,192000.,384000.,1234567.8,2000000.})for(unsigned b:{1u,17u,256u,1024u}){run<float>(rate,b);run<double>(rate,b);}std::puts("72 rate/block/precision cases; 1152 guarded processing calls; silence-tail and reference parity passed");}
