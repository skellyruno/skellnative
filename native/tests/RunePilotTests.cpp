#include <SkellNative/RuneGainPilot.h>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <limits>
#include <cstdio>

using namespace skellnative;
int main() {
    constexpr std::size_t frames=1027;
    std::array<float,frames> a{},b{},c{},d{},e{},f{},g0{},g1{};
    std::size_t compared=0;
    for(double rate:{44100.0,48000.0,96000.0,192000.0}) {
        for(float gain:{0.f,.125f,.5f,1.f,1.5f,2.f,4.f,-1.f,5.f,
                        std::numeric_limits<float>::quiet_NaN()}) {
            for(std::size_t i=0;i<frames;++i) {
                a[i]=static_cast<float>(.8*std::sin(6.283185307179586*440.0*double(i)/rate));
                b[i]=-a[i]*.7f;
            }
            a[0]=std::numeric_limits<float>::quiet_NaN();
            a[1]=std::numeric_limits<float>::infinity();
            a[2]=-0.f;
            a[3]=std::numeric_limits<float>::max();
            a[4]=-std::numeric_limits<float>::max();
            c=a;d=b;e=a;f=b;g0=a;g1=b;
            Gain ref; rune_pilot::Gain generated; rune_pilot::VectorGain vector; rune_pilot::AudioGain audio;
            ref.setLinear(gain);generated.setLinear(gain);vector.setLinear(gain);audio.setLinear(gain);
            if(!ref.process({{a.data(),b.data()},2,frames})||
               !generated.process({{c.data(),d.data()},2,frames})||
               !vector.process({{e.data(),f.data()},2,frames})||!audio.process({{g0.data(),g1.data()},2,frames})) return 1;
            if(std::memcmp(a.data(),c.data(),sizeof(a))||std::memcmp(b.data(),d.data(),sizeof(b))||std::memcmp(a.data(),e.data(),sizeof(a))||std::memcmp(b.data(),f.data(),sizeof(b))||std::memcmp(a.data(),g0.data(),sizeof(a))||std::memcmp(b.data(),g1.data(),sizeof(b))) return 2;
            compared+=2*frames;
        }
    }
    // Deterministic arbitrary float32 bit patterns, including subnormal,
    // nonfinite and near-overflow samples. Compare exact scalar or SIMD build.
    std::uint32_t rng=0x534b454cu;
    auto next=[&]() noexcept {
        rng=rng*1664525u+1013904223u;
        return rng;
    };
    for(unsigned batch=0;batch<128;++batch) {
        const float gain=static_cast<float>(next()%40001u)/10000.f;
        for(std::size_t i=0;i<frames;++i){
            auto bits=next();std::memcpy(&a[i],&bits,sizeof(bits));
            bits=next();std::memcpy(&b[i],&bits,sizeof(bits));
        }
        c=a;d=b;e=a;f=b;g0=a;g1=b;
        Gain ref;rune_pilot::Gain generated; rune_pilot::VectorGain vector; rune_pilot::AudioGain audio;
        ref.setLinear(gain);generated.setLinear(gain);vector.setLinear(gain);audio.setLinear(gain);
        if(!ref.process({{a.data(),b.data()},2,frames})||
           !generated.process({{c.data(),d.data()},2,frames})||
               !vector.process({{e.data(),f.data()},2,frames})||!audio.process({{g0.data(),g1.data()},2,frames})) return 6;
        if(std::memcmp(a.data(),c.data(),sizeof(a))||std::memcmp(b.data(),d.data(),sizeof(b))||std::memcmp(a.data(),e.data(),sizeof(a))||std::memcmp(b.data(),f.data(),sizeof(b))||std::memcmp(a.data(),g0.data(),sizeof(a))||std::memcmp(b.data(),g1.data(),sizeof(b))) return 7;
        compared+=2*frames;
    }
    rune_pilot::Gain g;
    if(!g.process({{nullptr,nullptr},2,0})||g.process({{nullptr,nullptr},2,8})) return 3;
    for(int i=0;i<=1000;++i){
        const double mix=i/1000.0;
        double y=-9;
        if(!skelly_rune_rt::sk_blend(-.5,.25,mix,y)||y!=(-.5+mix*.75)) return 4;
    }
    double sentinel=17;
    if(skelly_rune_rt::sk_blend(std::numeric_limits<double>::quiet_NaN(),.1,.5,sentinel)||sentinel!=17) return 5;
    std::printf("PASS: %zu bitwise Gain samples per generated backend (scalar, vector and audio-f32); 1001 blend cases\n",compared);
}
