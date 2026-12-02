#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>

namespace skellnative::spatial {
// Selected positive-frequency bins of a real, already-windowed frame.
// Uses even/odd symmetry to halve the dot-product length. No heap or locks.
template<std::size_t N, std::size_t MaxBins=5> class SparseBins {
    static_assert(N>=128 && N<=1024 && !(N&(N-1)),"bounded FFT size");
    static_assert(MaxBins>0 && MaxBins<N/2,"positive bins only");
    static constexpr std::size_t H=N/2;
public:
    using Complex=std::complex<double>;
    using Frame=std::array<std::array<double,N>,4>;
    using Bins=std::array<std::array<Complex,4>,MaxBins>;
    using Correction=std::array<Complex,MaxBins>;
    void prepare(std::size_t count) noexcept {
        count_=std::min(count,MaxBins);
        constexpr double basisPi=3.1415926535897932384626433832795;
        for(std::size_t k=0;k<count_;++k)for(std::size_t i=1;i<H;++i){
            const double angle=2*basisPi*static_cast<double>((k+1)*i)/static_cast<double>(N);
            cosine_[k][i-1]=std::cos(angle);sine_[k][i-1]=std::sin(angle);
        }
    }
    void analyse(const Frame& x,Bins& bins) const noexcept {
        for(std::size_t c=0;c<4;++c){
            std::array<double,H-1> even{},odd{};
            for(std::size_t i=1;i<H;++i){even[i-1]=x[c][i]+x[c][N-i];odd[i-1]=x[c][i]-x[c][N-i];}
            for(std::size_t k=0;k<count_;++k){
                double re0=0,re1=0,im0=0,im1=0;
                std::size_t i=0;
                for(;i+1<H-1;i+=2){
                    re0+=even[i]*cosine_[k][i];re1+=even[i+1]*cosine_[k][i+1];
                    im0-=odd[i]*sine_[k][i];im1-=odd[i+1]*sine_[k][i+1];
                }
                for(;i<H-1;++i){re0+=even[i]*cosine_[k][i];im0-=odd[i]*sine_[k][i];}
                const double endpoints=x[c][0]+((k&1)?x[c][H]:-x[c][H]);
                bins[k][c]={endpoints+re0+re1,im0+im1};
            }
        }
    }
    // Inverse of a Hermitian selected-bin correction, plus the reference.
    void reconstruct(const std::array<double,N>& reference,const Correction& correction,
                     std::array<double,N>& output) const noexcept {
        output=reference;
        constexpr double scale=2./static_cast<double>(N);
        for(std::size_t k=0;k<count_;++k){
            const double re=scale*correction[k].real(),im=scale*correction[k].imag();
            output[0]+=re;output[H]+=(k&1)?re:-re;
            for(std::size_t i=1;i<H;++i){
                const double a=re*cosine_[k][i-1],b=im*sine_[k][i-1];
                output[i]+=a-b;output[N-i]+=a+b;
            }
        }
    }
private:
    std::size_t count_{};
    std::array<std::array<double,H-1>,MaxBins> cosine_{},sine_{};
};
} // namespace skellnative::spatial
