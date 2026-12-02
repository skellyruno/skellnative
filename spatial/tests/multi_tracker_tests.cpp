#include <SkellNative/MultiDirectionTracker.h>
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace skellnative::spatial;
using namespace skellnative::spatial::direction_detail;
void check(bool v,const char* msg){if(!v){std::cerr<<msg<<'\n';std::exit(1);}}
double angle(DirectionPoint a,DirectionPoint b){return std::acos(std::clamp(dot(a,b),-1.,1.))*180./3.14159265358979323846;}
int main(){
 for(double dt:{.01,.02,.04}){
  MultiDirectionTracker tracker;std::array<std::uint64_t,3> ids{};double error=0,worst=0;unsigned samples=0,missing=0;
  for(int frame=0;frame<static_cast<int>(6./dt);++frame){const double t=frame*dt;
   std::array<DirectionObservation,3> truth{{directionObservation(2.8+.44*t,.2),directionObservation(5.44-.44*t,.2),directionObservation(-.7+.10*t,-.5)}};
   auto obs=truth;for(std::size_t j=0;j<3;++j){const double f=static_cast<double>(j);obs[j]=directionObservation(std::atan2(truth[j].unit.y,truth[j].unit.x)+.008*std::sin(frame*1.9+f),std::asin(truth[j].unit.z)+.008*std::cos(frame*2.3+f));}
   // At the unresolved crossing, only one peak is available.
   if(std::abs(t-3.)<.10)obs[1].valid=false;
   if(t>4.1&&t<4.23)obs[2].valid=false;
   if(frame%2)std::swap(obs[0],obs[2]);
   if(frame%3)std::swap(obs[0],obs[1]);
   auto out=tracker.update(obs,dt);
   if(frame==5){for(std::size_t j=0;j<3;++j){double best=10;for(const auto& q:out)if(q.valid&&angle(q.unit,truth[j].unit)<best){best=angle(q.unit,truth[j].unit);ids[j]=q.id;}check(ids[j]!=0,"acquisition");}check(ids[0]!=ids[1]&&ids[1]!=ids[2]&&ids[0]!=ids[2],"unique ids");}
   if(frame>5)for(std::size_t j=0;j<3;++j){bool found=false;for(const auto& q:out)if(q.valid&&q.id==ids[j]){found=true;const double e=angle(q.unit,truth[j].unit);error+=e*e;worst=std::max(worst,e);++samples;if(!q.observed)++missing;check(e<12.,"identity switch or excess error");}check(found,"track lost");}
  }
  std::cout<<dt<<" crossings RMSE "<<std::sqrt(error/samples)<<" worst "<<worst<<" predicted "<<missing<<'\n';
  check(missing>0&&worst<12.,"crossing and dropout");
  for(int i=0;i<40;++i){auto q=tracker.update({},dt);if(i==39)for(auto x:q)check(!x.valid,"expiry");}
  auto q=tracker.update({directionObservation(0.,0.),{},{}},dt);for(auto x:q)check(!x.valid,"birth confirmation");
  q=tracker.update({directionObservation(0.,0.),{},{}},dt);q=tracker.update({directionObservation(0.,0.),{},{}},dt);check(q[0].valid&&q[0].id>3,"new ID after expiry");
  for(int i=0;i<100;++i){q=tracker.update({directionObservation(0.,0.),i%5==0?directionObservation(2.,.5):DirectionObservation{},{}},dt);unsigned count=0;for(auto x:q)if(x.valid)++count;check(count==1,"isolated false birth");}
  q=tracker.update({},std::numeric_limits<double>::quiet_NaN());for(auto x:q)check(!x.valid,"invalid interval");
 }
 // Variable measurement cadence, invalid unit, and explicit dropout expiry.
 MultiDirectionTracker variable;std::uint64_t saved=0;double t=0,worst=0;
 for(int i=0;i<300;++i){const double dt=.012+.003*(i%7);t+=dt;
  const auto truth=directionObservation(-3.1+.5*t,.4*std::sin(.6*t));
  auto observation=truth;if(i>=100&&i<105)observation.valid=false;
  if(i==180)observation={{std::numeric_limits<double>::infinity(),0,0},true};
  const auto tracks=variable.update({observation,{},{}},dt);
  if(i==5){check(tracks[0].valid,"variable cadence acquisition");saved=tracks[0].id;}
  if(i>5){check(tracks[0].valid&&tracks[0].id==saved,"variable cadence continuity");worst=std::max(worst,angle(tracks[0].unit,truth.unit));if(i==180)check(!tracks[0].observed,"invalid direction abstention");}
 }
 std::cout<<"variable cadence worst "<<worst<<'\n';check(worst<8.,"variable cadence error");
}
