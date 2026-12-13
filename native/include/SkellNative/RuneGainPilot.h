#pragma once
// Generated-language gain pilot. Opt-in reference only; not the SIMD replacement.
#include <SkellNative/Dsp.h>
#include "NativeRuneGain.hpp"
#include "NativeRuneVector.hpp"
#include "NativeRuneAudio.hpp"
namespace skellnative::rune_pilot {
static_assert(std::numeric_limits<float>::is_iec559 && sizeof(float)==4);
inline float toFloat(double y) noexcept {
    constexpr auto max=std::numeric_limits<float>::max();
    constexpr double edge=double(max)+0x1p103;
    return y>=edge?std::numeric_limits<float>::infinity()
        : y<=-edge?-std::numeric_limits<float>::infinity()
        : y>double(max)?max:y<-double(max)?-max:static_cast<float>(y);
}
class Gain final {
public:
    void setLinear(float v) noexcept { linear_=clampFinite(v,0.f,4.f,1.f); }
    bool process(Block b) const noexcept {
        if(!b.valid()) return false;
        for(std::size_t ch=0;ch<b.channelCount;++ch)
            for(std::size_t i=0;i<b.frames;++i) {
                const float x=finiteOrZero(b.channel[ch][i]);
                double y=0.0;
                if(!skelly_rune_rt::sk_gain(x,linear_,y)) return false;
                // Preserve the existing scalar/SIMD float32 multiply contract,
                // including overflow to infinity for extreme finite input.
                b.channel[ch][i]=toFloat(y);
            }
        return true;
    }
private:
    float linear_=1.f;
};
class VectorGain final {
public:
    void setLinear(float v) noexcept { linear_=clampFinite(v,0.f,4.f,1.f); }
    bool process(Block b) const noexcept {
        if(!b.valid())return false;
        using skelly_rune_vector::Pair;
        const Pair level{linear_,linear_};
        for(std::size_t ch=0;ch<b.channelCount;++ch){
            auto* x=b.channel[ch];
            std::size_t i=0;
            for(;b.frames-i>=2;i+=2){
                Pair out{};
                if(!skelly_rune_vector::sk_gain({finiteOrZero(x[i]),finiteOrZero(x[i+1])},level,out))return false;
                x[i]=toFloat(out[0]);x[i+1]=toFloat(out[1]);
            }
            if(i<b.frames){
                double y=0;
                if(!skelly_rune_rt::sk_gain(finiteOrZero(x[i]),linear_,y))return false;
                x[i]=toFloat(y);
            }
        }
        return true;
    }
private:
    float linear_=1.f;
};
class AudioGain final {
public:
    void setLinear(float v) noexcept { linear_=clampFinite(v,0.f,4.f,1.f); }
    bool process(Block b) const noexcept {
        if(!b.valid())return false;
        for(std::size_t ch=0;ch<b.channelCount;++ch)
            if(!skelly_rune_audio::sk_gain(b.channel[ch],b.frames,linear_))return false;
        return true;
    }
private:
    float linear_=1.f;
};
} // namespace skellnative::rune_pilot
