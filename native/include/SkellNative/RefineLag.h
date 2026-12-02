#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace skellnative::spatial {
// Worker-side, fixed-overlap, positive-polarity waveform refinement. This is
// deliberately not a source-identity check or an automatic audio correction.
struct RefinedLag { double samples{}, similarity{}, margin{}; bool valid{}; };
inline RefinedLag refineLag(const float* source,const float* candidate,std::size_t n,int radius) noexcept {
    if(!source||!candidate||radius<2||radius>64||n>4096||n<static_cast<std::size_t>(2*radius+64))return {};
    std::array<double,4096>a{},b{};
    for(std::size_t i=0;i<n;++i){
        if(!std::isfinite(source[i])||!std::isfinite(candidate[i]))return {};
        a[i]=source[i];b[i]=candidate[i];
    }
    // Mild preemphasis helps discriminate voiced pitch periods without relying
    // exclusively on unreliable high-frequency PHAT bins.
    for(std::size_t i=n-1;i>0;--i){a[i]-=.85*a[i-1];b[i]-=.85*b[i-1];}
    const auto begin=static_cast<std::size_t>(radius+3),end=n-begin;
    const double count=static_cast<double>(end-begin);
    double sx=0,xx=0;for(std::size_t i=begin;i<end;++i){sx+=a[i];xx+=a[i]*a[i];}
    xx-=sx*sx/count;if(xx<1e-16)return {};
    const auto score=[&](int lag,double frac) noexcept {
        double sy=0,yy=0,xy=0;
        // Cubic interpolator is used for offline analysis only. The fixed
        // interior support makes every candidate use the same source samples.
        const double w0=-frac*(frac-1)*(frac-2)/6.,w1=(frac+1)*(frac-1)*(frac-2)/2.,
                     w2=-(frac+1)*frac*(frac-2)/2.,w3=(frac+1)*frac*(frac-1)/6.;
        for(std::size_t i=begin;i<end;++i){
            const auto j=static_cast<std::size_t>(static_cast<int>(i)+lag);
            const double y=w0*b[j-1]+w1*b[j]+w2*b[j+1]+w3*b[j+2];
            sy+=y;yy+=y*y;xy+=a[i]*y;
        }
        yy-=sy*sy/count;xy-=sx*sy/count;
        return yy>1e-16?std::clamp(xy/std::sqrt(xx*yy),-1.,1.):0.;
    };
    std::array<double,129> scores{};int best=0;double peak=-2.;
    for(int k=-radius;k<=radius;++k){const double q=score(k,0.);scores[static_cast<std::size_t>(k+radius)]=q;if(q>peak){peak=q;best=k;}}
    if(std::abs(best)>=radius||peak<.65)return {static_cast<double>(best),peak,0.,false};
    double rival=-1.;
    // Compare distinct local maxima, not adjacent points in a broad main lobe.
    for(int k=-radius;k<=radius;++k){
        if(std::abs(k-best)<=2)continue;
        const auto i=static_cast<std::size_t>(k+radius);
        if((k==-radius||scores[i]>=scores[i-1])&&(k==radius||scores[i]>=scores[i+1]))rival=std::max(rival,scores[i]);
    }
    const auto idx=static_cast<std::size_t>(best+radius);
    const double curvature=2*peak-scores[idx-1]-scores[idx+1];
    const double margin=peak-rival;
    if(curvature<1e-5||margin<.06)return {static_cast<double>(best),peak,margin,false};
    // Eight sub-sample intervals on each side, followed by parabolic refinement.
    std::array<double,17> fine{};int maximum=8;double finePeak=-2.;
    for(int k=0;k<=16;++k){const double offset=(k-8)*.125;const int whole=offset<0?-1:0;
        fine[static_cast<std::size_t>(k)]=score(best+whole,offset-whole);
        if(fine[static_cast<std::size_t>(k)]>finePeak){finePeak=fine[static_cast<std::size_t>(k)];maximum=k;}}
    if(maximum==0||maximum==16)return {static_cast<double>(best),peak,margin,false};
    const auto m=static_cast<std::size_t>(maximum);const double c=fine[m-1]-2*fine[m]+fine[m+1];
    const double delta=c< -1e-12?std::clamp(.5*(fine[m-1]-fine[m+1])/c,-.5,.5):0.;
    const double lag=best+(maximum-8+delta)*.125;
    return {lag,finePeak,margin,std::abs(lag)<radius&&finePeak>=.65};
}
} // namespace skellnative::spatial
