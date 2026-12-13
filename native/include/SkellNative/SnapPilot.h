#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#ifdef SKELLNATIVE_SNAP_LANG
#include "SnapCoreLang.h"
#else
#include "SnapCore.h" // Hash-verified extracted source, no JUCE dependency.
#endif

namespace skellnative::snap_pilot {
#ifdef SKELLNATIVE_SNAP_LANG
namespace core = snap_lang;
#else
namespace core = snap;
#endif

// Physical values from the approved JUCE processor. These are not normalized
// VST3 values. The future controller must preserve JUCE parameter mappings.
struct Controls {
    int key = 0, scale = 0;
    std::uint16_t notes = 0x0fffu;
    float refHz = 440.f, retuneMs = 25.f, amount = 100.f, humanize = 0.f, minHz = 80.f;
    int latencyIndex = 2, mode = 0;
};
inline constexpr double latencyChoices[] = {0.0, 1.0, 2.5, 5.0, 10.0};
inline std::uint16_t effectiveMask(const Controls& c) noexcept {
    constexpr unsigned patterns[] = {0x0fff, 0x0ab5, 0x05ad, 0x0295, 0x04a9};
    if (c.scale >= 0 && c.scale < 5) {
        const unsigned r = static_cast<unsigned>(((c.key % 12) + 12) % 12);
        const auto p = patterns[c.scale];
        return static_cast<std::uint16_t>(((p << r) | (p >> (12u-r))) & 0x0fffu);
    }
    const auto mask = static_cast<std::uint16_t>(c.notes & 0x0fffu);
    return mask ? mask : static_cast<std::uint16_t>(0x0fff);
}
inline bool valid(const Controls& c) noexcept {
    return c.key >= 0 && c.key < 12 && c.scale >= 0 && c.scale < 6
        && c.latencyIndex >= 0 && c.latencyIndex < 5 && c.mode >= 0 && c.mode < 2
        && std::isfinite(c.refHz) && c.refHz >= 400.f && c.refHz <= 480.f
        && std::isfinite(c.retuneMs) && c.retuneMs >= 0.f && c.retuneMs <= 500.f
        && std::isfinite(c.amount) && c.amount >= 0.f && c.amount <= 100.f
        && std::isfinite(c.humanize) && c.humanize >= 0.f && c.humanize <= 60.f
        && std::isfinite(c.minHz) && c.minHz >= 40.f && c.minHz <= 400.f;
}
inline bool sameControls(const Controls& a,const Controls& b) noexcept {
    const auto same=[](float x,float y){return std::memcmp(&x,&y,sizeof(float))==0;};
    return a.key==b.key && a.scale==b.scale && a.notes==b.notes &&
        a.latencyIndex==b.latencyIndex && a.mode==b.mode &&
        same(a.refHz,b.refHz) && same(a.retuneMs,b.retuneMs) && same(a.amount,b.amount) &&
        same(a.humanize,b.humanize) && same(a.minHz,b.minHz);
}
inline core::Params parameters(const Controls& c) noexcept {
    core::Params p;
    p.mask = effectiveMask(c);
    p.refHz = c.refHz;
    p.retuneMs = c.retuneMs;
    p.amount = double(c.amount) * 0.01;
    p.humanize = c.humanize;
    p.minHz = c.minHz;
    p.latencyMs = latencyChoices[std::clamp(c.latencyIndex, 0, 4)];
    p.mode = c.mode == 1 ? 1 : 0;
    return p;
}
class Engine {
public:
    // Only on the preparation thread; reference engine allocates here.
    bool prepare(double rate, int channels, const Controls& c) {
        ready_ = false;
        controlsReady_=false;
        if (!std::isfinite(rate) || rate < 8000.0 || rate > 192000.0
            || channels < 1 || channels > 2 || !valid(c)) return false;
        core_.prepare(rate, channels);
        core_.setParams(parameters(c));
        core_.reset();
        channels_ = channels;
        ready_ = true;
        return true;
    }
    // Exact block-boundary parameter update contract of reference processor.
    // No allocations or host calls added to the callback by this adapter.
    bool process(float* const* io, int channels, int frames, const Controls& c) noexcept {
        if (!ready_ || channels != channels_ || frames < 0) return false;
        const bool changed=!controlsReady_ || !sameControls(c,lastControls_);
        if (changed && !valid(c)) return false;
        if (frames > 0) {
            if (!io) return false;
            for (int i=0; i<channels; ++i) if (!io[i]) return false;
            if(channels==2 && io[0]==io[1]) return false;
        }
        if (changed) {
            core_.setParams(parameters(c));
            lastControls_=c;controlsReady_=true;
        }
        if (frames > 0) core_.process(io, channels, frames);
        return true;
    }
    bool reset(const Controls& c) noexcept {
        if (!ready_ || !valid(c)) return false;
        core_.setParams(parameters(c));
        core_.reset();
        controlsReady_=false;
        return true;
    }
    int reportedLatency() const noexcept { return ready_ ? core_.latencySamples() : 0; }
    int actualDelay() const noexcept { return ready_ ? core_.actualDelaySamples() : 0; }
    core::Telemetry telemetry() const { return core_.telemetry(); }
private:
    core::Engine core_;
    Controls lastControls_{};
    int channels_ = 0;
    bool ready_ = false, controlsReady_=false;
};
} // namespace skellnative::snap_pilot
