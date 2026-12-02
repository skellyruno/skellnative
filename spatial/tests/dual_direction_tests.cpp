#include <SkellNative/DualDirectionWeights.h>
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace skellnative::spatial;
using namespace skellnative::spatial::direction_detail;
void check(bool ok,const char* s){if(!ok){std::cerr<<s<<'\n';std::exit(1);}}
int main(){
 const DirectionArray geometry{{{0,0,0},{.04,0,0},{0,.04,0},{0,0,.04}}};
 const DirectionPoint a{1,0,0},b{0,1,0};
 double worst=0,bestNull=1,maximumNorm=0;
 for(int f=0;f<=24000;f+=25){const double hz=f;const auto w=dualDirectionWeights(geometry,a,b,hz);check(w.valid,"weights valid");
  const auto steer=[&](DirectionPoint u){DirectionVector v{};for(std::size_t j=0;j<4;++j)v[j]=std::polar(1.,6.283185307179586*hz*dot(geometry[j],u)/343.);return v;};
  const auto sa=steer(a),sb=steer(b);
  for(std::size_t j=0;j<2;++j){const auto target=j?sb:sa,other=j?sa:sb;const auto& weight=w.weights[j];const double error=std::abs(directionInner(weight,target)-1.);worst=std::max(worst,error);const double norm2=directionInner(weight,weight).real();maximumNorm=std::max(maximumNorm,norm2);check(error<1e-10&&norm2<=1.00000001,"unity response and noise norm bound");if(hz>=800&&hz<=2400)bestNull=std::min(bestNull,std::abs(directionInner(weight,other)));if(hz>=4000)check(weight[0]==std::complex<double>(1,0)&&weight[1]==std::complex<double>{},"out of band reference");}
 }
 check(bestNull<1e-10,"well-conditioned interference null");
 for(double az:{0.,.0000001,.01,.1}){const auto w=dualDirectionWeights(geometry,a,{std::cos(az),std::sin(az),0},1000.);check(w.valid,"near-coincident valid");for(const auto& x:w.weights)check(directionInner(x,x).real()<1.000001,"near-coincident bound");}
 check(!dualDirectionWeights(geometry,{},b,1000.).valid,"invalid direction");check(!dualDirectionWeights(geometry,a,b,std::numeric_limits<double>::infinity()).valid,"invalid frequency");
 std::cout<<"max target response error "<<worst<<" best null "<<bestNull<<" max weight norm squared "<<maximumNorm<<'\n';
}
