#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace skellnative {
// Fixed-size, allocation-free radix-2 FFT, preserving the reference
// butterfly order. Each advance unit is a permutation or one butterfly.
// No buffer ownership, locks, work queue or worker thread in audio processing.
template<int N> class SlicedFft {
    static_assert(N>=2 && (N&(N-1))==0);
public:
    void init(double pi) noexcept {
        int bits=0;while((1<<bits)<N)++bits;
        for(int i=0;i<N;++i){
            int r=0;for(int b=0;b<bits;++b)if(i&(1<<b))r|=1<<(bits-1-b);
            rev_[std::size_t(i)]=r;
        }
        for(int i=0;i<N/2;++i){
            const double a=-2.0*pi*i/N;
            cos_[std::size_t(i)]=float(std::cos(a));sin_[std::size_t(i)]=float(std::sin(a));
        }
        cancel();
    }
    void begin() noexcept {perm_=0;len_=2;base_=0;k_=0;}
    void cancel() noexcept {perm_=N;len_=N*2;base_=0;k_=0;}
    bool advance(float* re,float* im,int budget) noexcept {
        while(budget>0 && perm_<N){
            const int i=perm_++,j=rev_[std::size_t(i)];
            if(j>i){std::swap(re[i],re[j]);std::swap(im[i],im[j]);}
            --budget;
        }
        while(budget>0 && len_<=N){
            const int half=len_>>1,step=N/len_;
            const float wr=cos_[std::size_t(k_*step)],wi=sin_[std::size_t(k_*step)];
            const int a=base_+k_,b=a+half;
            const float tr=re[b]*wr-im[b]*wi,ti=re[b]*wi+im[b]*wr;
            re[b]=re[a]-tr;im[b]=im[a]-ti;re[a]+=tr;im[a]+=ti;
            --budget;
            if(++k_==half){k_=0;base_+=len_;if(base_==N){base_=0;len_<<=1;}}
        }
        return perm_==N && len_>N;
    }
private:
    std::array<int,N> rev_{};
    std::array<float,N/2> cos_{},sin_{};
    int perm_=N,len_=2*N,base_=0,k_=0;
};
} // namespace skellnative
