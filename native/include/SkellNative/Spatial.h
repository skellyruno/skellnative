#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace skellnative::spatial {
// Bounded analysis primitives. Caller owns all buffers. No allocation or locks.
// Run lag scans on an analysis worker, not an audio callback.
inline double clean(float x) noexcept { return std::isfinite(x) ? x : 0.0; }
struct StereoStats { double correlation{}, midPower{}, sidePower{}, balance{}; };
inline StereoStats stereo(const float* l, const float* r, std::size_t n) noexcept {
    if (!l || !r || !n || n > 4096) return {};
    double ll=0, rr=0, lr=0;
    for (std::size_t i=0; i<n; ++i) {
        const double a=clean(l[i]), b=clean(r[i]);
        ll+=a*a; rr+=b*b; lr+=a*b;
    }
    const double total=ll+rr;
    return {ll>1e-20 && rr>1e-20 ? std::clamp(lr/std::sqrt(ll*rr),-1.0,1.0):0.0,
            std::max(0.0,(total+2*lr)/(4*n)), std::max(0.0,(total-2*lr)/(4*n)),
            total>1e-20 ? (rr-ll)/total:0.0};
}
struct Lag { double samples{}, correlation{}, margin{}; bool valid{}; };
// Positive lag means b arrives later than a. Fixed overlap for every lag.
inline Lag estimateLag(const float* a, const float* b, std::size_t n, int radius) noexcept {
    if (!a || !b || radius<1 || radius>64 || n>4096 || n<static_cast<std::size_t>(2*radius+32)) return {};
    std::array<double,129> scores{};
    const auto start=static_cast<std::size_t>(radius), end=n-start;
    const double count=static_cast<double>(end-start);
    int best=0; double peak=-2;
    for (int k=-radius;k<=radius;++k) {
        double x=0,y=0,xx=0,yy=0,xy=0;
        for (std::size_t i=start;i<end;++i) {
            const double u=clean(a[i]),v=clean(b[static_cast<std::size_t>(static_cast<int>(i)+k)]);
            x+=u;y+=v;xx+=u*u;yy+=v*v;xy+=u*v;
        }
        xx-=x*x/count; yy-=y*y/count; xy-=x*y/count;
        const double s=xx>1e-20 && yy>1e-20 ? std::clamp(xy/std::sqrt(xx*yy),-1.0,1.0):0.0;
        scores[static_cast<std::size_t>(k+radius)]=s;
        if(s>peak){peak=s;best=k;}
    }
    double second=-1;
    for(int k=-radius;k<=radius;++k) if(std::abs(k-best)>1) second=std::max(second,scores[static_cast<std::size_t>(k+radius)]);
    double delta=0;
    if(best>-radius && best<radius){
        const auto i=static_cast<std::size_t>(best+radius);
        const double a0=scores[i-1], c=scores[i+1], curvature=a0-2*peak+c;
        if(curvature < -1e-12) delta=std::clamp(0.5*(a0-c)/curvature,-0.5,0.5);
    }
    const double margin=peak-second;
    return {best+delta,peak,margin, radius>=2 && std::abs(best)<radius && peak>=0.55 && margin>=0.08};
}
struct Point { double x{}, y{}; };
struct Direction { double azimuth{}, elevation{}, residual{}; bool valid{}; };
// Far-field planar array: arrival lags relative to mic 0; meters, radians.
// Returns the upper-hemisphere solution only; below-plane ambiguity is inherent.
inline Direction planarDirection(const std::array<Point,4>& p, const std::array<double,4>& lag,
                                 double rate, double speed=343.0) noexcept {
    if(!std::isfinite(rate)||rate<8000||rate>384000||!std::isfinite(speed)||speed<300||speed>380) return {};
    double xx=0,xy=0,yy=0,xb=0,yb=0;
    for(std::size_t i=1;i<4;++i){
        const double x=p[i].x-p[0].x,y=p[i].y-p[0].y,b=-(lag[i]-lag[0])*speed/rate;
        if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(b)||std::abs(x)>10||std::abs(y)>10||std::abs(b)>20) return {};
        xx+=x*x;xy+=x*y;yy+=y*y;xb+=x*b;yb+=y*b;
    }
    const double det=xx*yy-xy*xy;
    if(xx<1e-10||yy<1e-10||det<1e-6*xx*yy) return {};
    const double x=(yy*xb-xy*yb)/det,y=(xx*yb-xy*xb)/det;
    const double norm=std::hypot(x,y);
    if(!std::isfinite(norm)||norm>1.1||norm<0.03) return {};
    double error=0;
    for(std::size_t i=1;i<4;++i){
        const double e=lag[i]-lag[0]+((p[i].x-p[0].x)*x+(p[i].y-p[0].y)*y)*rate/speed;
        error+=e*e;
    }
    const double rms=std::sqrt(error/3);
    return {std::atan2(y,x),std::acos(std::min(1.0,norm)),rms,rms<=0.75};
}
// Fixed-storage causal fractional delay, linear interpolation. No allocation.
// Intended for alignment; not a phase-transparent broadband resampler.
class FractionalDelay {
public:
    void reset() noexcept { history_.fill(0); pos_=0; }
    float process(float input,double samples) noexcept {
        samples=std::isfinite(samples)?std::clamp(samples,0.0,64.0):0.0;
        history_[pos_]=static_cast<float>(clean(input));
        const auto k=static_cast<std::size_t>(samples);
        const double f=samples-static_cast<double>(k);
        const double a=history_[(pos_+128-k)%128],b=history_[(pos_+127-k)%128];
        pos_=(pos_+1)%128;
        return static_cast<float>(a+(b-a)*f);
    }
private:
    std::array<float,128> history_{};
    std::size_t pos_{};
};
} // namespace skellnative::spatial
