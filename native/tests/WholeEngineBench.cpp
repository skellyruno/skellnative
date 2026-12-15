#include "ZeroLatencyEngine.h"
#include "ZeroLatencyEngineLang.h"
#include "SnapCore.h"
#include "SnapCoreLang.h"
#include <SkellNative/SnapPilot.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <memory>
#include <vector>
using Clock=std::chrono::steady_clock;
constexpr int instances=8,blocks=256,rate=48000;
struct Audio {std::vector<float> l,r,s,t;};
static Audio signal(int n){
    Audio a;const auto count=std::size_t(n*instances*blocks);
    a.l.resize(count);a.r.resize(count);a.s.resize(count);a.t.resize(count);
    for(std::size_t k=0;k<count;++k){
        const auto instance=(k/std::size_t(n))%instances;
        const auto sample=(k/std::size_t(n*instances))*std::size_t(n)+k%std::size_t(n);
        const double t=6.283185307179586*double(sample)/rate,phase=.13*double(instance);
        a.l[k]=float(.3*std::sin(213*t+phase)+.07*std::sin(426*t));
        a.r[k]=float(.24*std::cos(213*t+phase)+.06*std::cos(639*t));
        a.s[k]=float(.4*std::sin(880*t+phase));a.t[k]=float(.3*std::cos(1100*t));
    }return a;
}
struct Result{double nsPerFrame, p99Us,maxUs;std::size_t misses;Audio audio;};
template<class Callback> Result run(const Audio& input,int n,Callback&& process){
    Audio out=input;std::array<double,blocks> durations{};
    std::size_t misses=0;
    const double budget=1.e6*double(n)/rate;
    for(int b=0;b<blocks;++b){
        const auto start=Clock::now();
        for(int i=0;i<instances;++i){
            const std::size_t k=std::size_t((b*instances+i)*n);
            float* io[]{out.l.data()+k,out.r.data()+k};
            const float* sc[]{out.s.data()+k,out.t.data()+k};
            if(!process(i,b,io,sc,n))return {-1.,0.,0.,0,{}};
        }
        durations[std::size_t(b)]=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
        if(durations[std::size_t(b)]>budget)++misses;
    }
    double total=0.;for(double d:durations)total+=d;
    std::sort(durations.begin(),durations.end());
    return {total*1000./double(n*blocks*instances),durations[253],durations.back(),misses,std::move(out)};
}
static bool exact(const Result& a,const Result& b){
    return a.nsPerFrame>0.&&b.nsPerFrame>0.&&a.audio.l.size()==b.audio.l.size()&&
        !std::memcmp(a.audio.l.data(),b.audio.l.data(),a.audio.l.size()*sizeof(float))&&
        !std::memcmp(a.audio.r.data(),b.audio.r.data(),a.audio.r.size()*sizeof(float));
}
template<class Engine> static Result spacer(const Audio& input,int n,int hold){
    std::array<std::unique_ptr<Engine>,instances> e;
    for(auto& x:e){x=std::make_unique<Engine>();x->prepare(rate);}
    return run(input,n,[&](int i,int b,float* const* io,const float* const* sc,int frames){
        skell::SpacerParams p{};p.power=true;p.amount=.8f;p.smooth=.3f;p.link=.7f;
        p.attackMs=5.f+float((b/hold)%11);p.releaseMs=100.f+float((b/hold)%7);
        p.lowHz=50.f;p.highHz=12000.f;p.pan=.1f;
        e[std::size_t(i)]->setParams(p);e[std::size_t(i)]->process(io,sc,2,2,frames);return true;
    });
}
template<class Engine,class Params> static Result snapRaw(const Audio& input,int n,int hold){
    std::array<std::unique_ptr<Engine>,instances> e;
    for(auto& x:e){x=std::make_unique<Engine>();x->prepare(rate,2);Params p{};p.mask=0x0ab5;p.mode=1;p.retuneMs=5.;p.latencyMs=2.5;p.amount=1.;p.refHz=440.;p.humanize=0.;p.minHz=80.;x->setParams(p);x->reset();}
    return run(input,n,[&](int i,int b,float* const* io,const float* const*,int frames){
        Params p{};p.mask=0x0ab5;p.mode=1;p.retuneMs=5.+double((b/hold)%11);
        p.latencyMs=2.5;p.amount=1.;p.refHz=440.;p.humanize=0.;p.minHz=80.;
        e[std::size_t(i)]->setParams(p);e[std::size_t(i)]->process(io,2,frames);return true;
    });
}
static Result snapCached(const Audio& input,int n,int hold){
    using namespace skellnative::snap_pilot;
    std::array<std::unique_ptr<Engine>,instances> e;
    Controls c;c.scale=5;c.notes=0x0ab5;c.mode=1;c.retuneMs=5.f;
    for(auto& x:e){x=std::make_unique<Engine>();if(!x->prepare(rate,2,c))return {-1.,0.,0.,0,{}};}
    return run(input,n,[&](int i,int b,float* const* io,const float* const*,int frames){
        c.retuneMs=5.f+float((b/hold)%11);return e[std::size_t(i)]->process(io,2,frames,c);
    });
}
int main(){
    for(int n:{16,64,256})for(int hold:{1,32}){
        const auto input=signal(n);
        std::array<double,3> spRaw{},spLang{},snRaw{},snCache{};
        Result a,b,c,d;
        std::size_t misses[4]{};
        for(int trial=0;trial<3;++trial){
            if(trial%2==0){a=spacer<skell::ZeroLatencyEngine>(input,n,hold);b=spacer<skell::ZeroLatencyEngineLang>(input,n,hold);
                c=snapRaw<snap::Engine,snap::Params>(input,n,hold);d=snapCached(input,n,hold);}
            else{d=snapCached(input,n,hold);c=snapRaw<snap::Engine,snap::Params>(input,n,hold);
                b=spacer<skell::ZeroLatencyEngineLang>(input,n,hold);a=spacer<skell::ZeroLatencyEngine>(input,n,hold);}
            if(!exact(a,b)||!exact(c,d)){std::printf("Parity failed block=%d hold=%d spacer=%d snap=%d\n",n,hold,int(exact(a,b)),int(exact(c,d)));return 1;}
            for(const auto* r:{&a,&b,&c,&d})for(float x:r->audio.l)if(!std::isfinite(x))return 2;
            spRaw[trial]=a.nsPerFrame;spLang[trial]=b.nsPerFrame;snRaw[trial]=c.nsPerFrame;snCache[trial]=d.nsPerFrame;
            misses[0]+=a.misses;misses[1]+=b.misses;misses[2]+=c.misses;misses[3]+=d.misses;
        }
        for(auto* v:{&spRaw,&spLang,&snRaw,&snCache})std::sort(v->begin(),v->end());
        std::printf("Engine bench frames=%d hold=%d instances=%d Spacer ref=%.3f lang=%.3f Snap ref=%.3f cached=%.3f ns/stereo-frame; last trial p99 us %.3f/%.3f/%.3f/%.3f; misses all trials %zu/%zu/%zu/%zu\n",
            n,hold,instances,spRaw[1],spLang[1],snRaw[1],snCache[1],a.p99Us,b.p99Us,c.p99Us,d.p99Us,misses[0],misses[1],misses[2],misses[3]);
    }
    std::puts("PASS: whole DSP engines with identical audio, 8 instances, held and changing controls; not physical DAW");
}
