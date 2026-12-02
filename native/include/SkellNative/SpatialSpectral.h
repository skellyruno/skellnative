#pragma once
#include "Spatial.h"
#include <complex>
#include <limits>

namespace skellnative::spatial {
using Complex = std::complex<double>;
constexpr double pi = 3.14159265358979323846;
// Analysis-worker FFT; fixed storage and bounded work, no heap allocation.
template<std::size_t N> void fft(std::array<Complex,N>& x,bool inverse=false) noexcept {
    static_assert(N>=2 && !(N&(N-1)),"power of two required");
    for(std::size_t i=1,j=0;i<N;++i){
        std::size_t bit=N>>1;
        for(;j&bit;bit>>=1) j^=bit;
        j^=bit;
        if(i<j) std::swap(x[i],x[j]);
    }
    for(std::size_t len=2;len<=N;len*=2){
        const double theta=(inverse?2:-2)*pi/static_cast<double>(len);
        const Complex step{std::cos(theta),std::sin(theta)};
        for(std::size_t i=0;i<N;i+=len){
            Complex w{1,0};
            for(std::size_t j=0;j<len/2;++j){
                const Complex a=x[i+j],b=w*x[i+j+len/2];
                x[i+j]=a+b;x[i+j+len/2]=a-b;w*=step;
            }
        }
    }
    if(inverse) for(auto& v:x) v/=static_cast<double>(N);
}
// Positive lag means second channel arrives later. n <= N/2 prevents wraparound.
// Peak and margin are PHAT-domain quantities, not Pearson coefficients.
template<std::size_t N=2048> Lag gccPhat(const float* a,const float* b,std::size_t n,int radius) noexcept {
    static_assert(N<=8192 && N>=128,"bounded worker workspace");
    if(!a||!b||radius<2||radius>64||n>N/2||n<static_cast<std::size_t>(2*radius+32)) return {};
    std::array<Complex,N> x{},y{};
    double ma=0,mb=0;
    for(std::size_t i=0;i<n;++i){ma+=clean(a[i]);mb+=clean(b[i]);}
    ma/=n;mb/=n;
    double ea=0,eb=0;
    for(std::size_t i=0;i<n;++i){const double u=clean(a[i])-ma,v=clean(b[i])-mb;x[i]=u;y[i]=v;ea+=u*u;eb+=v*v;}
    if(ea<1e-16||eb<1e-16)return {};
    fft(x);fft(y);
    const double floor=1e-8*std::sqrt(ea*eb);
    std::size_t used=0;
    for(std::size_t i=0;i<N;++i){const Complex c=y[i]*std::conj(x[i]);const double m=std::abs(c);if(i&&m>floor){x[i]=c/m;++used;}else x[i]=0;}
    if(used<N/16)return {};
    fft(x,true);
    const auto score=[&](int k){return x[static_cast<std::size_t>(k<0?static_cast<int>(N)+k:k)].real()*static_cast<double>(N)/used;};
    int best=0;double peak=-2,second=-1;
    for(int k=-radius;k<=radius;++k) if(score(k)>peak){peak=score(k);best=k;}
    for(int k=-radius;k<=radius;++k) if(std::abs(k-best)>1)second=std::max(second,score(k));
    double d=0;
    if(std::abs(best)<radius){const double l=score(best-1),r=score(best+1),c=l-2*peak+r;if(c<-1e-12)d=std::clamp(.5*(l-r)/c,-.5,.5);}
    const double margin=peak-second;
    return {best+d,peak,margin,std::abs(best)<radius&&peak>.15&&margin>.08};
}
struct BandStats { double left{},right{},coherence{},phase{},balance{};bool valid{}; };
// Accumulate cross-spectra over independent windows BEFORE calculating coherence.
// Hann-windowed, one-sided power normalized by N * window energy.
template<std::size_t N=512> class StereoBands {
public:
    static_assert(N>=128&&N<=2048&&!(N&(N-1)),"bounded FFT");
    void reset() noexcept { ll_.fill(0);rr_.fill(0);lr_.fill({});frames_=0; }
    bool add(const float* l,const float* r) noexcept {
        if(!l||!r||frames_>=4096)return false;
        std::array<Complex,N> a{},b{};double energy=0;
        for(std::size_t i=0;i<N;++i){const double w=.5-.5*std::cos(2*pi*i/(N-1));a[i]=w*clean(l[i]);b[i]=w*clean(r[i]);energy+=w*w;}
        fft(a);fft(b);
        for(std::size_t k=0;k<=N/2;++k){const double s=(k==0||k==N/2?1.:2.)/(N*energy);ll_[k]+=s*std::norm(a[k]);rr_[k]+=s*std::norm(b[k]);lr_[k]+=s*a[k]*std::conj(b[k]);}
        ++frames_;return true;
    }
    BandStats band(double rate,double low,double high) const noexcept {
        if(frames_<2||!std::isfinite(rate)||rate<=0||!std::isfinite(low)||!std::isfinite(high)||low<0||high<=low||high>rate*.5)return {};
        double l=0,r=0;Complex c{};
        for(std::size_t k=0;k<=N/2;++k){const double hz=k*rate/N;if(hz>=low&&hz<=high){l+=ll_[k];r+=rr_[k];c+=lr_[k];}}
        l/=frames_;r/=frames_;c/=frames_;
        const bool valid=l>1e-16&&r>1e-16;
        return {l,r,valid?std::clamp(std::norm(c)/(l*r),0.,1.):0.,valid?std::arg(c):0.,l+r>1e-16?(r-l)/(r+l):0.,valid};
    }
private:
    std::array<double,N/2+1> ll_{},rr_{};
    std::array<Complex,N/2+1> lr_{};
    unsigned frames_{};
};
// Four-tap Lagrange delay. Interior interpolation with one sample of causal
// baseline latency; range 1..64 samples total. Keep delay fixed or smooth externally.
class CubicDelay {
public:
    void reset() noexcept { h_.fill(0);p_=0; }
    float process(float x,double delay) noexcept {
        delay=std::isfinite(delay)?std::clamp(delay,1.,64.):1.;
        const auto k=static_cast<std::size_t>(delay);const double t=delay-k;
        h_[p_]=static_cast<float>(clean(x));
        const auto at=[&](std::size_t q){return static_cast<double>(h_[(p_+128-q)%128]);};
        const double v=-t*(t-1)*(t-2)*at(k-1)/6+(t+1)*(t-1)*(t-2)*at(k)/2-(t+1)*t*(t-2)*at(k+1)/2+(t+1)*t*(t-1)*at(k+2)/6;
        p_=(p_+1)%128;
        return static_cast<float>(std::clamp(v,-static_cast<double>(std::numeric_limits<float>::max()),static_cast<double>(std::numeric_limits<float>::max())));
    }
private:std::array<float,128> h_{};std::size_t p_{};
};
// Steer off the audio thread. Delays are relative arrival times in samples.
// Fixed steering, one sample minimum baseline latency; output is mono average.
class Beamformer4 {
public:
    bool prepare(const std::array<double,4>& arrival) noexcept {
        for(double a:arrival)if(!std::isfinite(a)||std::abs(a)>1e6)return false;
        const auto range=std::minmax_element(arrival.begin(),arrival.end());
        if(*range.second-*range.first>63)return false;
        for(std::size_t i=0;i<4;++i){delays_[i]=1+*range.second-arrival[i];lines_[i].reset();}
        return true;
    }
    float process(const std::array<float,4>& x) noexcept {
        double y=0;for(std::size_t i=0;i<4;++i)y+=.25*lines_[i].process(x[i],delays_[i]);return static_cast<float>(y);
    }
private:std::array<CubicDelay,4> lines_{};std::array<double,4> delays_{{1,1,1,1}};
};
} // namespace skellnative::spatial
