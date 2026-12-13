#include <SkellNative/SnapPilot.h>
#include <array>
#include <cmath>
#include <cstring>
#include <iostream>
#include <vector>

using namespace skellnative::snap_pilot;

int main() {
    constexpr double latencies[] = {0, 1, 2.5, 5, 10};
    constexpr unsigned masks[] = {0x0fff, 0x0ab5, 0x05ad, 0x0295, 0x04a9};
    int cases = 0;
    for (double sr : {44100., 48000., 96000., 192000.}) {
        for (int mode : {0, 1}) for (int latency=0; latency<5; ++latency) {
            for (int channels : {1, 2}) {
                Controls c;
                c.mode=mode; c.latencyIndex=latency; c.key=3; c.scale=2; c.retuneMs=0.f;
                snap::Params ref;
                ref.mask = static_cast<std::uint16_t>(((masks[2]<<3)|(masks[2]>>9))&0xfffu);
                ref.refHz=440; ref.retuneMs=0; ref.amount=1; ref.humanize=0; ref.minHz=80;
                ref.latencyMs=latencies[latency]; ref.mode=mode;
                Engine pilot; snap::Engine original;
                if(!pilot.prepare(sr, channels, c)) return 1;
                original.prepare(sr,channels); original.setParams(ref); original.reset();
                if(pilot.reportedLatency()!=original.latencySamples() ||
                   pilot.actualDelay()!=original.actualDelaySamples()) return 2;
                if(latency==0 && pilot.reportedLatency()!=0) return 3;
                const int frames=static_cast<int>(sr*0.12);
                std::array<std::vector<float>,2> a,b;
                for(int ch=0;ch<channels;++ch) {
                    a[ch].resize(frames);
                    for(int i=0;i<frames;++i)
                        a[ch][i]=static_cast<float>(0.18*std::sin(6.283185307179586*213.0*i/sr)
                           +0.05*std::sin(6.283185307179586*426.0*i/sr+ch*0.1));
                    b[ch]=a[ch];
                }
                for(int off=0;off<frames;) {
                    int n=std::min(257,frames-off);
                    float* ap[]={a[0].data()+off,channels==2?a[1].data()+off:nullptr};
                    float* bp[]={b[0].data()+off,channels==2?b[1].data()+off:nullptr};
                    if(!pilot.process(ap,channels,n,c)) return 4;
                    original.setParams(ref); original.process(bp,channels,n);
                    off+=n;
                }
                for(int ch=0;ch<channels;++ch) {
                    if(std::memcmp(a[ch].data(),b[ch].data(),a[ch].size()*sizeof(float))) return 5;
                    for(float x:a[ch]) if(!std::isfinite(x)) return 6;
                }
                ++cases;
            }
        }
    }
    Controls c; c.scale=5; c.notes=0;
    if(effectiveMask(c)!=0x0fff) return 7;
    c.notes=0x20;
    if(effectiveMask(c)!=0x20) return 8;
    Engine e;
    if(e.prepare(0,2,c) || e.process(nullptr,2,1,c)) return 9;
    // Parameter-only callbacks and live automation, including every latency
    // mode, scale, mode and explicit reset. Compare to the exact pinned core.
    for(double sr:{44100.,48000.,96000.,192000.}) {
        Controls p;
        Engine live;
        snap::Engine ref;
        if(!live.prepare(sr,2,p))return 10;
        ref.prepare(sr,2);ref.setParams(parameters(p));ref.reset();
        std::array<float,257> left{},right{},a{},b{};
        for(int block=0;block<128;++block){
            p.latencyIndex=block%5;p.mode=(block/5)%2;p.key=block%12;p.scale=block%6;
            p.retuneMs=float(block%50);p.amount=float(block%101);
            p.humanize=float(block%61);p.minHz=40.f+float(block%361);
            if(!live.process(nullptr,2,0,p))return 11;
            ref.setParams(parameters(p));
            if(live.reportedLatency()!=ref.latencySamples()||live.actualDelay()!=ref.actualDelaySamples())return 12;
            if(block%19==0){
                if(!live.reset(p))return 13;
                ref.reset();
            }
            for(std::size_t i=0;i<left.size();++i){
                const double t=double(block*257)+double(i);
                left[i]=float(.2*std::sin(6.283185307179586*213.*t/sr));
                right[i]=float(.1*std::cos(6.283185307179586*277.*t/sr));
            }
            a=left;b=right;
            float* bad[]{left.data(),left.data()};
            if(live.process(bad,2,257,p)||left!=a)return 14;
            float* x[]{left.data(),right.data()};float* y[]{a.data(),b.data()};
            if(!live.process(x,2,257,p))return 15;
            ref.setParams(parameters(p));ref.process(y,2,257);
            if(std::memcmp(left.data(),a.data(),sizeof(a))||std::memcmp(right.data(),b.data(),sizeof(b)))return 16;
            for(float v:left)if(!std::isfinite(v))return 17;
            for(float v:right)if(!std::isfinite(v))return 18;
        }
    }
    std::cout << cases << " exact reference/core adapter cases and 512 automated stereo blocks passed\n";
}
