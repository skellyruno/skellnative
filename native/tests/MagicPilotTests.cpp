#include <SkellNative/MagicPilot.h>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <chrono>
#include <algorithm>
using namespace skellnative;
using magic_pilot::Color;
static float reference(float sample,float drive,float bias,float mix) noexcept {
    sample=finiteOrZero(sample);
    const float x=sample*drive+bias;
    const float wet=x-x*std::abs(x)*.25f;
    return finiteOrZero(sample+mix*(wet-sample));
}
int main(){
    constexpr std::size_t N=1029;
    std::array<float,N> a{},b{},x{},y{},u{},v{};
    std::uint32_t seed=0x534b454cu;
    auto next=[&](){seed=seed*1664525u+1013904223u;return seed;};
#ifdef SKELLNATIVE_MAGIC_RUNTIME
    Color color,split(skelly_magic_auto::Policy::scalar);
    if(split.architecture()!=skelly_magic_auto::Architecture::scalar ||
       (color.architecture()==skelly_magic_auto::Architecture::avx2)!=skelly_magic_auto::avx2Available())return 15;
#else
    Color color,split;
#endif
    std::size_t compared=0;
    for(double rate:{44100.,48000.,96000.,192000.}){
        for(unsigned j=0;j<64;++j){
            const float d=float(next()%4001u)/1000.f,h=float(next()%2001u)/1000.f-1.f,m=float(next()%1001u)/1000.f;
            if(!color.configure(d,h,m)||!split.configure(d,h,m))return 1;
            for(std::size_t i=0;i<N;++i){
                if(j<32){
                    a[i]=float(.8*std::sin(6.283185307179586*220.*double(i+j*N)/rate));
                    b[i]=float(.6*std::cos(6.283185307179586*331.*double(i+j*N)/rate));
                }else{
                    auto bits=next();std::memcpy(&a[i],&bits,4);
                    bits=next();std::memcpy(&b[i],&bits,4);
                }
                x[i]=reference(a[i],d,h,m);y[i]=reference(b[i],d,h,m);
            }
            u=a;v=b;
            if(!color.process({{a.data(),b.data()},2,N}))return 2;
            if(std::memcmp(a.data(),x.data(),sizeof(a))||std::memcmp(b.data(),y.data(),sizeof(b)))return 3;
            for(std::size_t i=0;i<N;){
                const auto count=std::min<std::size_t>(N-i,17+(i%61));
                if(!split.process({{u.data()+i,v.data()+i},2,count}))return 4;
                i+=count;
            }
            if(std::memcmp(a.data(),u.data(),sizeof(a))||std::memcmp(b.data(),v.data(),sizeof(b)))return 5;
            for(float z:a)if(!std::isfinite(z))return 6;
            for(float z:b)if(!std::isfinite(z))return 7;
            compared+=N*2;
        }
    }
    // Recording-sized blocks, held parameters and live control changes.
    for(double rate:{44100.,48000.,96000.,192000.}){
        for(std::size_t n:{16u,32u,64u,128u}){
          for(unsigned stride:{1u,4u}){
            float d=1.f,h=0.f,m=1.f;
            for(unsigned block=0;block<128;++block){
                if(block%stride==0){
                    d=float(next()%4001u)/1000.f;
                    h=block%8==0?-0.f:float(next()%2001u)/1000.f-1.f;
                    m=float(next()%1001u)/1000.f;
                    if(!color.configure(d,h,m))return 16;
                    if(color.configure(d,h,std::numeric_limits<float>::infinity()))return 17;
                }
                const std::size_t offset=block%8;
                a.fill(-0.f);b.fill(0.f);
                for(std::size_t k=offset;k<offset+n;++k){
                    const double time=double(k+block*n)/rate;
                    a[k]=float(.8*std::sin(6.283185307179586*220.*time));
                    b[k]=float(.4*std::cos(6.283185307179586*331.*time));
                }
                x=a;y=b;
                for(std::size_t k=offset;k<offset+n;++k){
                    x[k]=reference(a[k],d,h,m);y[k]=reference(b[k],d,h,m);
                }
                if(!color.process({{a.data()+offset,b.data()+offset},2,n}))return 18;
                if(std::memcmp(a.data(),x.data(),sizeof(a))||std::memcmp(b.data(),y.data(),sizeof(b)))return 19;
                compared+=2*n;
            }
          }
        }
    }
    if(!color.configure(1,0,.5f))return 8;
    if(color.configure(2,0,std::numeric_limits<float>::quiet_NaN()))return 9;
    a.fill(.25f);x=a;
    if(color.process({{a.data(),a.data()},2,N})||a!=x)return 10;
    if(color.process({{a.data(),nullptr},2,N})||a!=x)return 11;
    if(!color.process({{nullptr,nullptr},2,0}))return 12;
    if(!color.process({{a.data(),nullptr},1,N}))return 13;
    for(float z:a)if(z!=reference(.25f,1,0,.5f))return 14;
#ifdef SKELLNATIVE_MAGIC_RUNTIME
    std::printf("PASS: %zu fused stereo samples; runtime architecture=%d, forced scalar partition parity\n",compared,int(color.architecture()));
#else
    std::printf("PASS: %zu fused stereo samples at four rates, bitwise reference/partition parity and invalid controls; SIMD=%d\n",compared,int(skelly_magic::accelerated));
#endif
}
