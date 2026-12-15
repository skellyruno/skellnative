#pragma once
#include <SkellNative/Controls.h>
#include <SkellNative/SnapPilot.h>
#include <array>
#include <cstring>
#include <string_view>

namespace Skelly::NativeSnap {
using skellnative::sdk::NativeControl;
using skellnative::sdk::NativeControlFlags;
#include "SnapControls.inc"

using Values = std::array<float, controlCount>;
using skellnative::snap_pilot::Controls;
static_assert(controlCount == 21 && control_n11 - control_n0 == 11);
static_assert(controls[control_latency].steps == 4 && controls[control_latency].initial == 2);
static_assert(controls[control_retune].skew == 0.4f && snap_retune == 0.1f);
static_assert(controls[control_minhz].skew == 0.5f && snap_minhz == 1.f);

inline constexpr float interval(ControlIndex i) noexcept {
    switch(i) {
        case control_ref: return snap_ref;
        case control_retune: return snap_retune;
        case control_amount: return snap_amount;
        case control_humanize: return snap_humanize;
        case control_minhz: return snap_minhz;
        default: return 0.f;
    }
}
inline float plain(ControlIndex i, float n) noexcept {
    const auto& spec = controls[i];
    n = spec.canonical(n);
    if (spec.steps) return spec.plain(n);
    if (spec.skew != 1.f && n > 0.f) n = std::exp(std::log(n) / spec.skew);
    float value = spec.low + (spec.high-spec.low)*n;
    const float step = interval(i);
    if (step > 0.f)
        value = spec.low + step*std::floor((value-spec.low)/step + 0.5f);
    return std::clamp(value, spec.low, spec.high);
}
inline float normalized(ControlIndex i, float value) noexcept {
    const auto& spec = controls[i];
    const float step = interval(i);
    if (!std::isfinite(value)) value=spec.initial;
    value = std::clamp(value, spec.low, spec.high);
    if (step > 0.f) value = spec.low + step*std::floor((value-spec.low)/step+0.5f);
    return spec.normalized(value);
}
inline Values defaults() noexcept {
    Values result{};
    for (std::size_t i=0;i<result.size();++i)
        result[i] = normalized(static_cast<ControlIndex>(i),controls[i].initial);
    return result;
}
inline Controls decode(const Values& v) noexcept {
    const auto p = [&](ControlIndex i) { return plain(i,v[i]); };
    Controls c;
    c.key = static_cast<int>(p(control_key));
    c.scale = static_cast<int>(p(control_scale));
    c.notes = 0;
    for(int i=0;i<12;++i) if(p(static_cast<ControlIndex>(control_n0+i))>=0.5f)
        c.notes |= static_cast<std::uint16_t>(1u<<i);
    c.refHz=p(control_ref); c.retuneMs=p(control_retune);
    c.amount=p(control_amount); c.humanize=p(control_humanize); c.minHz=p(control_minhz);
    c.latencyIndex=static_cast<int>(p(control_latency));
    c.mode=static_cast<int>(p(control_mode));
    return c;
}
// Audio-thread-owned decoded snapshot. Compare exact float representations;
// never alias the controller's atomics or use a hash with possible collisions.
class DecodedControls {
public:
    const Controls& get(const Values& v) noexcept {
        if(!ready_ || std::memcmp(v.data(),last_.data(),v.size()*sizeof(float))) {
            physical_=decode(v);last_=v;ready_=true;
        }
        return physical_;
    }
    void invalidate() noexcept {ready_=false;}
private:
    Values last_{};
    Controls physical_{};
    bool ready_=false;
};
inline const char16_t* choiceLabel(ControlIndex i,int option) noexcept {
    if(static_cast<unsigned>(i)>=static_cast<unsigned>(controlCount) || option<0 || option>controls[i].steps) return nullptr;
    switch(i) {
        case control_key: return choices_key[option];
        case control_scale: return choices_scale[option];
        case control_latency: return choices_latency[option];
        case control_mode: return choices_mode[option];
        default: return controls[i].steps==1 ? (option ? u"On" : u"Off") : nullptr;
    }
}
} // namespace Skelly::NativeSnap
