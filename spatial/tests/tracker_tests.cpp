#include <SkellNative/DirectionTracker.h>
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace skellnative::spatial;
using namespace skellnative::spatial::direction_detail;
void check(bool ok,const char* msg){if(!ok){std::cerr<<msg<<'\n';std::exit(1);}}
constexpr double testPi=3.14159265358979323846;
DirectionPoint unit(double az,double el){return {std::cos(az)*std::cos(el),std::sin(az)*std::cos(el),std::sin(el)};}
JointDirectionEstimate observe(DirectionPoint u){return {u,0.,0.,.85,.04,true};}
double angle(DirectionPoint a,DirectionPoint b){return std::acos(std::clamp(dot(a,b),-1.,1.))*180./testPi;}
int main(){
 for(double dt:{.01,.02,.04}){
  DirectionTracker tracker;double raw=0,filtered=0,worst=0;unsigned count=0,rejected=0;
  for(int i=0;i<600;++i){const double t=i*dt;const auto truth=unit(2.9+.45*t,.35+.2*std::sin(.6*t));auto m=observe(unit(2.9+.45*t+.035*std::sin(i*1.9),.35+.2*std::sin(.6*t)+.04*std::cos(i*2.3)));
   const bool outlier=i>30&&i%23==0;if(outlier)m=observe(unit(-.5,-.8));if(i>30&&i%37==0)m.valid=false;
   const auto q=tracker.update(m,dt);if(i>30){check(q.valid,"track retained");if(outlier){check(!q.observed,"isolated jump rejected");++rejected;}if(m.valid){const double a=angle(m.unit,truth),b=angle(q.unit,truth);raw+=a*a;filtered+=b*b;worst=std::max(worst,b);++count;}}}
  std::cout<<dt<<" raw RMSE "<<std::sqrt(raw/count)<<" tracked RMSE "<<std::sqrt(filtered/count)<<" worst "<<worst<<" rejected "<<rejected<<'\n';check(filtered<raw*.15&&worst<12.,"moving outlier suppression");
  const auto next=observe(unit(-1.4,-.7));DirectionTrack q{};for(int i=0;i<3;++i){q=tracker.update(next,dt);}check(q.valid&&q.observed&&angle(q.unit,next.unit)<.01,"persistent relocation");
  q=tracker.update({},dt);check(q.valid&&!q.observed,"prediction marked");for(int i=0;i<30;++i)q=tracker.update({},dt);check(!q.valid,"expired dropout");
  for(int i=0;i<3;++i){q=tracker.update(next,dt);}check(q.valid,"reacquisition");check(!tracker.update(next,std::numeric_limits<double>::quiet_NaN()).valid,"invalid interval reset");
 }
}
