#pragma once
#include "RobustDirection.h"
#include <complex>
namespace skellnative::spatial {
// Known-direction two-output beamforming weights, for an existing STFT.
// Worker-side computation; caller must manage smoothing/overlap-add. Uses
// calibrated geometry, not stereo panning or speaker recognition.
using DirectionVector=std::array<std::complex<double>,4>;
struct DualDirectionWeights {std::array<DirectionVector,2> weights{};bool valid{};};
inline std::complex<double> directionInner(const DirectionVector& a,const DirectionVector& b) noexcept {
    std::complex<double> sum{};for(std::size_t i=0;i<4;++i)sum+=std::conj(a[i])*b[i];return sum;
}
inline DualDirectionWeights dualDirectionWeights(const DirectionArray& geometry,DirectionPoint first,DirectionPoint second,double hz) noexcept {
    using namespace direction_detail;
    if(!std::isfinite(hz)||hz<0||hz>96000)return {};
    const double n1=norm(first),n2=norm(second);
    if(!std::isfinite(n1)||!std::isfinite(n2)||n1<.99||n1>1.01||n2<.99||n2>1.01)return {};
    first=scale(first,1./n1);second=scale(second,1./n2);
    double aperture=0;
    for(const auto& a:geometry)for(const auto& b:geometry){const double d=norm(subtract(a,b));if(!std::isfinite(d)||d>10)return {};aperture=std::max(aperture,d);}
    if(aperture<.001)return {};
    // Above the conservative spatial Nyquist limit, prefer reference fidelity
    // to potentially aliased nulls. Smooth the transition across the upper 20%.
    const double fraction=hz*aperture/171.5;
    const double fade=std::clamp((1.-fraction)/.2,0.,1.);
    const double active=fade*fade*(3.-2.*fade);
    const auto steer=[&](DirectionPoint u){DirectionVector a{};for(std::size_t c=0;c<4;++c)a[c]=std::polar(1.,6.2831853071795864769*hz*dot(subtract(geometry[c],geometry[0]),u)/343.);return a;};
    const auto a=steer(first),b=steer(second);
    DualDirectionWeights result{};
    for(std::size_t i=0;i<2;++i){const auto& target=i?b:a;const auto& other=i?a:b;
        auto& w=result.weights[i];
        const auto projection=directionInner(other,target)*.25;
        const double residual=std::max(0.,4.-4.*std::norm(projection));
        // The null-space correction is orthogonal to the fixed distortionless
        // weights. Cap its norm so close sources cannot amplify noise without bound.
        const double extra=residual>1e-12?std::max(0.,1./residual-.25):0.;
        const double strength=residual>1e-12?std::min(1.,std::sqrt(.60/std::max(extra,1e-12))):0.;
        for(std::size_t c=0;c<4;++c){const auto fixed=.25*target[c];const auto correction=residual>1e-12?(target[c]-other[c]*projection)/residual-fixed:std::complex<double>{};
            w[c]=active*(fixed+strength*correction)+(c==0?1.-active:0.);}
    }
    result.valid=true;return result;
}
} // namespace skellnative::spatial
