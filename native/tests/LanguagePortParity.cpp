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
    // Exercise changing channel topology, sparse bell activation, freeze,
    // bypass and repeated reset. The reference keeps inactive channel state.
    {
        auto ref=std::make_unique<skell::ZeroLatencyEngine>();
        auto port=std::make_unique<skell::ZeroLatencyEngineLang>();
        for(double rate:{8000.,48000.,192000.}){
            ref->prepare(rate);port->prepare(rate);
            for(int block=0;block<240;++block){
                if(block%79==0){ref->reset();port->reset();}
                skell::SpacerParams p{};p.power=block%17!=0;
                p.amount=block%11==0?0.f:.8f;p.freeze=block%13<5;
                p.ms=block%47>=31;p.lowHz=block%19<9?800.f:20.f;
                p.highHz=block%19<9?1400.f:20000.f;
                ref->setParams(p);port->setParams(p);
                const int channels=block%7<3?1:2,side=block%9<2?0:channels;
                for(int i=0;i<N;++i){
                    const double z=6.283185307179586*double(block*N+i)/rate;
                    a[i]=float(.3*std::sin(220*z));b[i]=float(.2*std::cos(440*z));
                    s[i]=float(.4*std::sin(880*z));t[i]=float(.3*std::cos(660*z));
                }
                x=a;y=b;
                float* m[]{a.data(),b.data()};float* v[]{x.data(),y.data()};
                const float* sc[]{s.data(),t.data()};
                ref->process(m,side?sc:nullptr,channels,side,N);
                port->process(v,side?sc:nullptr,channels,side,N);
                if(std::memcmp(a.data(),x.data(),sizeof(a))||std::memcmp(b.data(),y.data(),sizeof(b)))return 16;
            }
        }
        std::puts("PASS: compact active bell chain and freeze across channel topology changes");
    }
    // Prove fused capture/permutation against the ordinary path, including
    // partial budgets, zero work, cancellation, and exact arithmetic order.
    {
        constexpr int size=128;
        skellnative::SlicedFft<size> ordinary,fused;
        ordinary.init(3.14159265358979323846);fused.init(3.14159265358979323846);
        std::array<float,size> re{},im{},fr{},fi{};
        for(int i=0;i<size;++i){
            re[i]=float(std::sin(i*.13));im[i]=float(std::cos(i*.17));
            const int dst=fused.reversedIndex(i);fr[dst]=re[i];fi[dst]=im[i];
        }
        ordinary.begin();fused.beginPermuted();
        if(fused.advance(fr.data(),fi.data(),0))return 13;
        int ordinaryUnits=0,fusedUnits=0;
        do{++ordinaryUnits;}while(!ordinary.advance(re.data(),im.data(),1));
        do{++fusedUnits;}while(!fused.advance(fr.data(),fi.data(),1));
        if(ordinaryUnits-fusedUnits!=size||std::memcmp(re.data(),fr.data(),sizeof(re))||std::memcmp(im.data(),fi.data(),sizeof(im)))return 14;
        fused.beginPermuted();fused.cancel();
        if(!fused.advance(fr.data(),fi.data(),0))return 15;
    }
    // The display snapshot is unchanged, but published in bounded slices.
    // At 4096 points: 64 permuted capture + 384 FFT + 32 bin steps = 480 frames.
    // Test several consecutive hops, a reset during a pending snapshot, and
    // the non-multiple-of-four detector tail at low sample rates.
    for(double rate:{8000.,44100.,48000.,96000.,192000.}){
        auto ref=std::make_unique<skell::ZeroLatencyEngine>();
        auto port=std::make_unique<skell::ZeroLatencyEngineLang>();
        ref->prepare(rate);port->prepare(rate);
        skell::SpacerParams params{};params.power=true;params.amount=.8f;
        params.smooth=.3f;params.attackMs=7.f;params.releaseMs=130.f;
        ref->setParams(params);port->setParams(params);
        std::array<float,skell::ZeroLatencyEngine::kDisp> rm{},rs{},rc{},pm{},ps{},pc{};
        float main0=0.f,main1=0.f,lang0=0.f,lang1=0.f,side0=0.f,side1=0.f;
        float* m[]{&main0,&main1};float* v[]{&lang0,&lang1};const float* sc[]{&side0,&side1};
        for(int cycle=0;cycle<2;++cycle){
            ref->reset();port->reset();
            for(int i=0;i<2048*3+600;++i){
                const double t=6.283185307179586*double(i)/rate;
                main0=lang0=float(.3*std::sin(230*t));main1=lang1=float(.2*std::cos(410*t));
                side0=float(.4*std::sin(880*t));side1=float(.2*std::cos(1320*t));
                ref->process(m,sc,2,2,1);port->process(v,sc,2,2,1);
                if(std::memcmp(&main0,&lang0,4)||std::memcmp(&main1,&lang1,4))return 11;
                if(i%2048==2047)ref->getDisplay(rm.data(),rs.data(),rc.data());
                if(i>=2048 && i%2048==599){
                    port->getDisplay(pm.data(),ps.data(),pc.data());
                    if(std::memcmp(rm.data(),pm.data(),sizeof(rm))||
                       std::memcmp(rs.data(),ps.data(),sizeof(rs))||
                       std::memcmp(rc.data(),pc.data(),sizeof(rc))){
                        std::printf("Display snapshot mismatch rate=%.0f frame=%d\n",rate,i);return 12;
                    }
                }
                if(cycle==0&&i==2150)break; // reset midway through snapshot FFT
            }
        }
    }
    std::puts("PASS: exact sliced spectrum snapshots at five rates and reset during pending FFT");
    if(!active)return 7;
    std::printf("PASS: Spacer Live %zu active-sidechain sample comparisons; Snap %zu sample comparisons, all modes/latencies, exact telemetry and delay\n",spacerSamples,snapSamples);
}
