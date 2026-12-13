#include "NativeEcho2.hpp"
#include <SkellNative/Dsp.h>
#include <array>
#include <cstdio>
#include <cmath>
#include <limits>
#include <memory>
using Engine=skelly_signal2_echo::Engine;
int main(){
    constexpr std::size_t N=257;
    std::array<float,N> a{},b{},x{},y{};
    auto e=std::make_unique<Engine>(),ref=std::make_unique<Engine>();
    for(double rate:{44100.,48000.,96000.,192000.}){
        if(!e->configure(rate,{1,20,.5f,.7f})||!ref->configure(rate,{1,20,.5f,.7f}))return 1;
        e->reset();ref->reset();
        for(std::size_t block=0;block<256;++block){
            // Same rate changes preserve state; smoothing must be partition invariant.
            const Engine::Values v{float(block%4+1),float(block%99+1),.65f,float(block%10)/10};
            if(!e->configure(rate,v)||!ref->configure(rate,v))return 2;
            for(std::size_t i=0;i<N;++i){
                const double t=double(block*N+i);
                a[i]=float(.3*std::sin(t*.03));b[i]=float(.2*std::cos(t*.01));
            }
            x=a;y=b;
            skellnative::Block whole{{a.data(),b.data()},2,N};
            if(!whole.valid()||!e->process(whole.channel.data(),whole.channelCount,whole.frames))return 3;
            for(std::size_t i=0;i<N;){
                const auto n=std::min<std::size_t>(N-i,37);
                float* q[]{x.data()+i,y.data()+i};
                if(!ref->process(q,2,n))return 4;
                i+=n;
            }
            if(a!=x||b!=y)return 5;
            for(float z:a)if(!std::isfinite(z))return 6;
            for(float z:b)if(!std::isfinite(z))return 7;
        }
    }
    std::puts("PASS: 526336 stateful generated Signal 2 samples across four rates; automated block partition invariance");
}
