#include <SkellNative/SpatialStream.h>
#include <chrono>
#include <cstdlib>
#include <iostream>
using namespace skellnative::spatial;
void check(bool x,const char* name){if(!x){std::cerr<<name<<'\n';std::exit(1);}}
int main(){
    SpatialStream<> stream;double maxError=0;
    for(int i=0;i<8192;++i){const float x=static_cast<float>(.3*std::sin(.13*i));const double out=stream.process({x,0,0,0});const double ref=i>=256?.3*std::sin(.13*(i-256)):0;maxError=std::max(maxError,std::abs(out-ref));}
    check(maxError<1e-6,"unity reconstruction and latency");
    const Array4 p{{{0,0},{.04,0},{0,.04},{.04,.04}}};check(stream.prepare(p,0,0,48000),"prepare");
    // Narrowband sources at FFT bin 8. Target and interference independent phases.
    const auto a=steering(p,0,0,1500),b=steering(p,pi/2,0,1500);double before=0,after=0;
    const auto start=std::chrono::steady_clock::now();
    for(int i=0;i<48000*4;++i){std::array<float,4> x{};for(std::size_t c=0;c<4;++c)x[c]=static_cast<float>((b[c]*std::polar(.25,2*pi*1500*i/48000)).real());const double y=stream.process(x,i>=48000);if(i>=24000&&i<48000)before+=y*y;if(i>=48000*3&&i<48000*3+24000)after+=y*y;}
    const double seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();check(stream.updates()>100,"continuous adaptation");check(after<before*.1,"adaptive attenuation");
    double targetError=0;for(int i=0;i<24000;++i){std::array<float,4>x{};for(std::size_t c=0;c<4;++c)x[c]=static_cast<float>((a[c]*std::polar(.25,2*pi*1500*i/48000)).real());const double y=stream.process(x,false);if(i>=1024){const double ref=.25*std::cos(2*pi*1500*(i-256)/48000);targetError+=(y-ref)*(y-ref);}}
    check(targetError/22976<.002,"target preservation");
    const std::array<Point3,4> tetra{{{0,0,0},{.035,0,0},{0,.035,0},{0,0,.035}}};
    for(double el:{-.6,.4}){const auto s=steering3(tetra,.7,el,2400);Matrix4 r{};for(std::size_t i=0;i<4;++i)for(std::size_t j=0;j<4;++j)r[i][j]=s[i]*std::conj(s[j])+(i==j?.01:0);MusicBin bin{eigenHermitian(r),2400,1};auto peak=scan3(tetra,&bin,1);check(peak.valid&&std::abs(wrap(peak.azimuth-.7))<.025&&std::abs(peak.elevation-el)<.025,"3D direction");}
    // Crossing with changing observation order and a three-frame dropout.
    Tracker2 tracker;std::array<Track,2> tracks{};std::size_t left=0;
    for(int i=0;i<40;++i){std::array<Peak,3> obs{};const double u=-.8+.04*i,v=.8-.04*i;
        if(i<18||i>20)obs[0]={u,1,true};
        obs[1]={v,1,true};if(i%2)std::swap(obs[0],obs[1]);tracks=tracker.update(obs,.1);
        if(i==0)left=tracks[0].azimuth<0?0:1;
    }
    check(tracks[left].active&&std::abs(tracks[left].azimuth-.76)<.1&&std::abs(tracks[1-left].azimuth+.76)<.1,"crossing with dropout");
    // Run real callback-sized batches with changing data and noise-gated adaptation.
    for(double rate:{44100.,48000.,96000.,192000.}){check(stream.prepare(p,.3,.1,rate),"rate prepare");
        double worst=0,total=0;unsigned missed=0;constexpr int blocks=3000;unsigned rng=19;
        for(int b0=0;b0<blocks;++b0){const auto begin=std::chrono::steady_clock::now();for(int i=0;i<128;++i){std::array<float,4>x{};for(auto& v:x){rng=1664525u*rng+1013904223u;v=static_cast<float>(rng>>8)/8388608.f-1.f;}check(std::isfinite(stream.process(x,b0%300<150)),"finite stress");}const double elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count();total+=elapsed;worst=std::max(worst,elapsed);if(elapsed>128/rate)++missed;}
        std::cout<<"rate="<<rate<<" latency_ms="<<256000/rate<<" mean_block_us="<<total*1e6/blocks<<" worst_block_us="<<worst*1e6<<" misses="<<missed<<"/"<<blocks<<'\n';
    }
    std::cout<<"reconstruction max error="<<maxError<<" adaptive improvement dB="<<10*std::log10(before/after)<<" target RMSE="<<std::sqrt(targetError/22976)<<" four seconds elapsed="<<seconds<<"\n";
}
