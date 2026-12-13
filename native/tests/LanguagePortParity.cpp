#include "ZeroLatencyEngine.h"
#include "ZeroLatencyEngineLang.h"
#include "SnapCore.h"
#include "SnapCoreLang.h"
#include <SkellNative/SnapPilot.h>
#include <chrono>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <algorithm>
#include <memory>
#include <vector>
int main(){
    constexpr int N=257;
    std::array<float,N> a{},b{},x{},y{},s{},t{};
    std::size_t spacerSamples=0,snapSamples=0;
    bool active=false;
    for(double rate:{44100.,48000.,96000.,192000.}){
        auto ref=std::make_unique<skell::ZeroLatencyEngine>();
        auto port=std::make_unique<skell::ZeroLatencyEngineLang>();
        ref->prepare(rate);port->prepare(rate);
        for(int block=0;block<192;++block){
            skell::SpacerParams p{};
            p.power=true;p.amount=block%24<20?.8f:0.f;p.attackMs=5.f;p.releaseMs=100.f;
            p.attackMs=block%31<15?5.f:17.f;p.releaseMs=block%37<18?100.f:240.f;
            p.smooth=.3f;p.link=.7f;p.lowHz=50.f;p.highHz=12000.f;
            p.ms=block>=96;p.pan=block%32<16?0.f:.2f;p.freeze=block%32>=24;
            ref->setParams(p);port->setParams(p);
            const int n=block%3==0?16:block%3==1?64:N;
            for(int i=0;i<n;++i){
                const double z=6.283185307179586*double(block*N+i)/rate;
                a[i]=float(.3*std::sin(220*z)+.2*std::sin(880*z));
                b[i]=float(.25*std::cos(330*z)+.1*std::cos(1100*z));
                s[i]=float(.4*std::sin(880*z));t[i]=float(.3*std::cos(1100*z));
            }
            x=a;y=b;
            const auto before=a;
            float* m[]{a.data(),b.data()};float* v[]{x.data(),y.data()};const float* sc[]{s.data(),t.data()};
            ref->process(m,sc,2,2,n);port->process(v,sc,2,2,n);
            if(std::memcmp(a.data(),x.data(),sizeof(a))||std::memcmp(b.data(),y.data(),sizeof(b)))return 1;
            active|=std::memcmp(a.data(),before.data(),sizeof(a))!=0;
            for(int i=0;i<n;++i)if(!std::isfinite(a[i])||!std::isfinite(b[i]))return 2;
            spacerSamples+=std::size_t(2*n);
        }
        for(int mode:{0,1})for(double latency:{0.,1.,2.5,5.,10.}){
            auto refSnap=std::make_unique<snap::Engine>();auto langSnap=std::make_unique<snap_lang::Engine>();
            auto cachedSnap=std::make_unique<skellnative::snap_pilot::Engine>();
            skellnative::snap_pilot::Controls cc;cc.mode=mode;cc.scale=5;cc.notes=0x0ab5;
            cc.latencyIndex=latency==0.?0:latency==1.?1:latency==2.5?2:latency==5.?3:4;cc.retuneMs=5.f;
            if(!cachedSnap->prepare(rate,2,cc))return 8;
            snap::Params p{};snap_lang::Params q{};
            refSnap->prepare(rate,2);langSnap->prepare(rate,2);
            p.mode=q.mode=mode;p.latencyMs=q.latencyMs=latency;p.retuneMs=q.retuneMs=5.;
            p.amount=q.amount=1.;p.humanize=q.humanize=0.;p.mask=q.mask=0x0ab5;
            refSnap->setParams(p);langSnap->setParams(q);refSnap->reset();langSnap->reset();
            for(int block=0;block<128;++block){
                p.retuneMs=q.retuneMs=double((block/4)%9);
                p.amount=q.amount=block%8==0?.5:1.;
                refSnap->setParams(p);langSnap->setParams(q);
                if(refSnap->latencySamples()!=langSnap->latencySamples()||refSnap->actualDelaySamples()!=langSnap->actualDelaySamples())return 3;
                for(int i=0;i<N;++i){
                    const double z=6.283185307179586*double(block*N+i)/rate;
                    a[i]=float(.2*std::sin(213*z)+.07*std::sin(426*z));
                    b[i]=float(.2*std::sin(213*z+.2)+.07*std::sin(426*z+.3));
                }
                x=a;y=b;s=a;t=b;
                cc.retuneMs=float(p.retuneMs);cc.amount=float(p.amount*100.);
                float* cached[]{s.data(),t.data()};
                if(!cachedSnap->process(cached,2,N,cc))return 9;
                float* m[]{a.data(),b.data()};float* v[]{x.data(),y.data()};
                refSnap->process(m,2,N);langSnap->process(v,2,N);
                if(std::memcmp(a.data(),x.data(),sizeof(a))||std::memcmp(b.data(),y.data(),sizeof(b)))return 4;
                if(std::memcmp(a.data(),s.data(),sizeof(a))||std::memcmp(b.data(),t.data(),sizeof(b)))return 10;
                for(int i=0;i<N;++i)if(!std::isfinite(a[i])||!std::isfinite(b[i]))return 5;
                const auto u=refSnap->telemetry();const auto w=langSnap->telemetry();
                if(u.inHz!=w.inHz||u.targetHz!=w.targetHz||u.cents!=w.cents||u.conf!=w.conf||u.targetNote!=w.targetNote||u.voiced!=w.voiced)return 6;
                snapSamples+=2*N;
            }
        }
    }
    if(!active)return 7;
    std::printf("PASS: Spacer Live %zu active-sidechain sample comparisons; Snap %zu sample comparisons, all modes/latencies, exact telemetry and delay\n",spacerSamples,snapSamples);
}
