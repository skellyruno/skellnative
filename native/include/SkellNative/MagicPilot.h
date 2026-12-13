#pragma once
// Experimental generated-language multi-operation DSP; not a shipping effect.
#include <SkellNative/Dsp.h>
#include "NativeMagic.hpp"
namespace skellnative::magic_pilot {
class Color final {
public:
    bool configure(float drive,float bias,float mix) noexcept {
        if(!std::isfinite(drive)||!std::isfinite(bias)||!std::isfinite(mix)||
           drive<0.f||drive>4.f||bias<-1.f||bias>1.f||mix<0.f||mix>1.f) return false;
        drive_=drive;bias_=bias;mix_=mix;
        return true;
    }
    bool process(Block b) const noexcept {
        if(!b.valid())return false;
        if(b.frames==0)return true;
        // Caller provides distinct, nonoverlapping planes.
        if(b.channelCount==2&&b.channel[0]==b.channel[1])return false;
        for(std::size_t c=0;c<b.channelCount;++c)
            if(!skelly_magic::sk_color(b.channel[c],b.frames,drive_,bias_,mix_))return false;
        return true;
    }
private:
    float drive_=1.f,bias_=0.f,mix_=1.f;
};
}
