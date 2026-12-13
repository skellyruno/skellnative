#pragma once
// Generated-language gain pilot. Opt-in reference only; not the SIMD replacement.
#include <SkellNative/Dsp.h>
#include "NativeRuneGain.hpp"
namespace skellnative::rune_pilot {
static_assert(std::numeric_limits<float>::is_iec559 && sizeof(float)==4);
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
                constexpr auto max=std::numeric_limits<float>::max();
                constexpr double edge=double(max)+0x1p103;
                b.channel[ch][i]=y>=edge?std::numeric_limits<float>::infinity()
                    : y<=-edge?-std::numeric_limits<float>::infinity()
                    : y>double(max)?max:y<-double(max)?-max:static_cast<float>(y);
            }
        return true;
    }
private:
    float linear_=1.f;
};
} // namespace skellnative::rune_pilot
