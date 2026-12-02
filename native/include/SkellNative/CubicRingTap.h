#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

namespace skellnative::spatial {
// Four-point Lagrange interpolation on a preallocated causal delay ring.
// write identifies the current (most recently pushed) sample. For delays
// below one sample, fall back to causal linear interpolation; no extra latency.
// Valid history is the caller's responsibility. No heap, locks or mutations.
inline float cubicRingTap(const float* data,std::size_t n,std::size_t write,double delay) noexcept {
    if(!data||n<4||write>=n)return 0.f;
    delay=std::isfinite(delay)?std::clamp(delay,0.,static_cast<double>(n-3)):0.;
    const auto k=static_cast<std::size_t>(delay);
    const double t=delay-static_cast<double>(k);
    const auto at=[&](std::size_t offset) noexcept {
        const auto index=write>=offset?write-offset:n-(offset-write);
        const float v=data[index];return std::isfinite(v)?static_cast<double>(v):0.;
    };
    if(t==0.)return static_cast<float>(at(k));
    if(k==0)return static_cast<float>(at(0)+(at(1)-at(0))*t);
    const double v=-t*(t-1)*(t-2)*at(k-1)/6+(t+1)*(t-1)*(t-2)*at(k)/2
                   -(t+1)*t*(t-2)*at(k+1)/2+(t+1)*t*(t-1)*at(k+2)/6;
    const double lim=static_cast<double>(std::numeric_limits<float>::max());
    return static_cast<float>(std::clamp(v,-lim,lim));
}
} // namespace skellnative::spatial
