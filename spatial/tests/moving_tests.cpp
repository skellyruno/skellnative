#include <SkellNative/SpatialMoving.h>
#include <SkellNative/MultiDirectionTracker.h>
#include <SkellNative/DualDirectionWeights.h>
#include <chrono>
#include <cstdlib>
#include <iostream>
using namespace skellnative::spatial;
void check(bool x,const char* msg){if(!x){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
 const Array4 p{{{0,0},{.04,0},{0,.04},{.04,.04}}};
 MovingSpatial<> f,g;check(f.prepare(p,0,0,48000)&&g.prepare(p,0,0,48000),"prepare");f.adaptive(false);
 const auto a=steering(p,0,0,1500),b=steering(p,pi/2,0,1537);double ef=0,eg=0;
 for(int i=0;i<96000;++i){std::array<float,4>x{};double ph=2*pi*1500*i/48000,mod=.55+.45*std::sin(2*pi*3*i/48000);for(std::size_t c=0;c<4;++c)x[c]=static_cast<float>((a[c]*std::polar(.15,ph)).real()+(b[c]*std::polar(.25*mod,ph+2*pi*37*i/48000+.7)).real());double y=f.process(x),z=g.process(x),ref=.15*std::cos(2*pi*1500*(i-256)/48000);if(i>48000){ef+=(y-ref)*(y-ref);eg+=(z-ref)*(z-ref);}}
 std::cout<<"blind improvement dB="<<10*std::log10(ef/eg)<<std::endl;check(eg<ef*.6,"blind adaptation");
 check(g.prepare(p,3,0,48000),"moving prepare");double err=0;unsigned n=0;
 for(int i=0;i<48000;++i){double az=wrap(3+.6*i/48000.);if(i%128==0)check(g.target(az,0),"target");auto t=steering(p,az,0,1500);std::array<float,4>x{};for(std::size_t c=0;c<4;++c)x[c]=static_cast<float>((t[c]*std::polar(.2,2*pi*1500*i/48000)).real());double y=g.process(x);if(i>2048){double ref=.2*std::cos(2*pi*1500*(i-256)/48000);err+=(y-ref)*(y-ref);++n;}}
 std::cout<<"moving RMSE="<<std::sqrt(err/n)<<std::endl;check(err/n<.0001,"moving preservation");
 const std::array<Point3,4> tetra{{{0,0,0},{.035,0,0},{0,.035,0},{0,0,.035}}};std::array<MusicBin,5> bins{};const Peak3 ta{-.7,.35,1,true},tb{1.1,-.45,1,true};
 for(std::size_t k=0;k<bins.size();++k){double hz=1400.+300.*static_cast<double>(k);auto u=steering3(tetra,ta.azimuth,ta.elevation,hz),v=steering3(tetra,tb.azimuth,tb.elevation,hz),refl=steering3(tetra,-2.,.1,hz);Matrix4 r{};for(std::size_t i=0;i<4;++i)for(std::size_t j=0;j<4;++j)r[i][j]=u[i]*std::conj(u[j])+.8*v[i]*std::conj(v[j])+.015*refl[i]*std::conj(refl[j])+(i==j?.02:0);bins[k]={eigenHermitian(r),hz,2};}
 auto peaks=scanMultiple3(tetra,bins.data(),bins.size(),2);check(peaks[0].valid&&peaks[1].valid,"3D peaks");double worst=std::min(std::max(separation3(ta,peaks[0]),separation3(tb,peaks[1])),std::max(separation3(ta,peaks[1]),separation3(tb,peaks[0])));std::cout<<"3D max error degrees="<<worst*180/pi<<std::endl;check(worst<.12,"3D directions");check(!scanMultiple3({},bins.data(),bins.size(),2)[0].valid,"geometry rejection");
 // Existing MUSIC peaks -> confirmed trajectory IDs -> bounded two-output weights.
 MultiDirectionTracker tracker;std::array<DirectionObservation,3> observations{};
 for(std::size_t i=0;i<2;++i)observations[i]=directionObservation(peaks[i].azimuth,peaks[i].elevation);
 std::array<MultiDirectionTrack,3> tracks{};
 for(int frame=0;frame<3;++frame)tracks=tracker.update(observations,.02);
 check(tracks[0].valid&&tracks[1].valid&&tracks[0].id!=tracks[1].id,"MUSIC trajectory acquisition");
 const auto firstId=tracks[0].id,secondId=tracks[1].id;
 std::swap(observations[0],observations[1]);tracks=tracker.update(observations,.02);
 check(tracks[0].id==firstId&&tracks[1].id==secondId&&tracks[0].observed&&tracks[1].observed,"MUSIC rank reorder");
 DirectionArray geometry{};for(std::size_t i=0;i<4;++i)geometry[i]={tetra[i].x,tetra[i].y,tetra[i].z};
 const auto dual=dualDirectionWeights(geometry,tracks[0].unit,tracks[1].unit,1800.);
 check(dual.valid,"tracked dual weights");
 for(const auto& weight:dual.weights)check(directionInner(weight,weight).real()<=1.00000001,"tracked weight norm");

 for(double rate:{48000.,96000.,192000.}){std::array<MovingSpatial<>,4> streams{};for(auto& s:streams)check(s.prepare(p,0,0,rate),"stress prepare");unsigned rng=19,miss=0;double total=0,peak=0;const int blocks=static_cast<int>(rate*10/128);for(int j=0;j<blocks;++j){auto start=std::chrono::steady_clock::now();for(int i=0;i<128;++i){std::array<float,4>x{};for(auto& z:x){rng=1664525u*rng+1013904223u;z=static_cast<float>(rng>>8)/8388608.f-1.f;}for(auto& s:streams)check(std::isfinite(s.process(x)),"finite stress");}double d=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();total+=d;peak=std::max(peak,d);if(d>128/rate)++miss;}std::cout<<"rate="<<rate<<" instances=4 blocks="<<blocks<<" mean_us="<<total*1e6/blocks<<" max_us="<<peak*1e6<<" misses="<<miss<<std::endl;}
}
