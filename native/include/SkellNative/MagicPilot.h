#pragma once
// Experimental generated-language multi-operation DSP; not a shipping effect.
#include <SkellNative/Dsp.h>
#ifdef SKELLNATIVE_MAGIC_RUNTIME
#include "dispatch.hpp"
#else
#include "NativeMagic.hpp"
#endif
namespace skellnative::magic_pilot {
class Color final {
public:
#if defined(SKELLNATIVE_MAGIC_RUNTIME) && defined(SKELLNATIVE_MAGIC_PREPARED)
    explicit Color(skelly_magic_auto::Policy policy=skelly_magic_auto::Policy::automatic) noexcept
        : prepared_(skelly_magic_auto::prepare_sk_color(policy)) {
        (void)prepared_.configure(1.f,0.f,1.f);
    }
    skelly_magic_auto::Architecture architecture() const noexcept {return prepared_.architecture();}
#elif defined(SKELLNATIVE_MAGIC_RUNTIME)
    explicit Color(skelly_magic_auto::Policy policy=skelly_magic_auto::Policy::automatic) noexcept
        : plan_(skelly_magic_auto::prepare(policy)) {}
    skelly_magic_auto::Architecture architecture() const noexcept {return plan_.architecture;}
#elif defined(SKELLNATIVE_MAGIC_PREPARED)
    Color() noexcept { (void)prepared_.configure(1.f,0.f,1.f); }
#endif
    bool configure(float drive,float bias,float mix) noexcept {
        if(!std::isfinite(drive)||!std::isfinite(bias)||!std::isfinite(mix)||
           drive<0.f||drive>4.f||bias<-1.f||bias>1.f||mix<0.f||mix>1.f) return false;
#ifdef SKELLNATIVE_MAGIC_PREPARED
        return prepared_.configure(drive,bias,mix);
#else
        drive_=drive;bias_=bias;mix_=mix;
        return true;
#endif
    }
    bool process(Block b) const noexcept {
        if(!b.valid())return false;
        if(b.frames==0)return true;
        // Caller provides distinct, nonoverlapping planes.
        if(b.channelCount==2&&b.channel[0]==b.channel[1])return false;
        for(std::size_t c=0;c<b.channelCount;++c)
#ifdef SKELLNATIVE_MAGIC_PREPARED
            if(!prepared_.process(b.channel[c],b.frames))return false;
#elif defined(SKELLNATIVE_MAGIC_RUNTIME)
            if(!plan_.sk_color(b.channel[c],b.frames,drive_,bias_,mix_))return false;
#else
            if(!skelly_magic::sk_color(b.channel[c],b.frames,drive_,bias_,mix_))return false;
#endif
        return true;
    }
private:
#if defined(SKELLNATIVE_MAGIC_RUNTIME) && defined(SKELLNATIVE_MAGIC_PREPARED)
    skelly_magic_auto::Prepared_sk_color prepared_;
#elif defined(SKELLNATIVE_MAGIC_PREPARED)
    skelly_magic::Prepared_sk_color prepared_;
#else
#ifdef SKELLNATIVE_MAGIC_RUNTIME
    const skelly_magic_auto::Plan plan_;
#endif
    float drive_=1.f,bias_=0.f,mix_=1.f;
#endif
};
}
