#pragma once
#include "SpatialMoving.h"
namespace skellnative::spatial {
// R6 opt-in engine: rank-one guard, staggered solves, cached steering.
// Same-thread control; no concurrent mutation. No heap or locks.
template<std::size_t N=256> class RobustSpatial {
    static_assert(N>=128&&N<=1024&&!(N&(N-1)),"bounded FFT");
    static constexpr std::size_t H=N/2,B=H+1;
public:
    static constexpr std::size_t latency=N;
    bool prepare(const Array4& p,double az,double el,double rate) noexcept {
        if(!std::isfinite(rate)||rate<8000||rate>192000||!std::isfinite(az)||!std::isfinite(el)||std::abs(el)>pi/2)return false;
        double aperture=0,xx=0,xy=0,yy=0;
        for(auto a:p){const double x=a.x-p[0].x,y=a.y-p[0].y;xx+=x*x;xy+=x*y;yy+=y*y;for(auto b:p){const double d=std::hypot(a.x-b.x,a.y-b.y);if(!std::isfinite(d)||d>10)return false;aperture=std::max(aperture,d);}}
        if(aperture<.001||xx*yy-xy*xy<1e-6*xx*yy||xx<=0||yy<=0)return false;
        p_=p;rate_=rate;az_=desiredAz_=wrap(az);el_=desiredEl_=el ;
        input_={};ola_={};cov_={};position_=filled_=hop_=frames_=0;
        for(std::size_t i=0;i<N;++i){window_[i]=std::sin(pi*(i+.5)/N);std::size_t j=i,r=0;for(std::size_t b=N;b>1;b>>=1){r=(r<<1)|(j&1);j>>=1;}reverse_[i]=r;}
        for(std::size_t i=0;i<H;++i)twiddle_[i]=std::polar(1.,-2*pi*i/N);
        wideMix_=0.;
        for(std::size_t k=0;k<B;++k){active_[k]=k>0&&k<H&&k*rate/N*aperture<=171.5; steer_[k]=k>0&&k<H?steering(p_,az_,el_,k*rate_/N):Vector4{{1,0,0,0}};weights_[k]=goal_[k]=fixed(k);}
        prepared_=true;return true;
    }
    bool target(double az,double el) noexcept {if(!std::isfinite(az)||!std::isfinite(el)||std::abs(el)>pi/2)return false;desiredAz_=wrap(az);desiredEl_=el;return true;}
    void adaptive(bool on) noexcept {adapt_=on;}
    // Explicit known target direction, not blind high-band localization.
    void broadband(bool on) noexcept {wide_=on;}
    float process(const std::array<float,4>& x) noexcept {
        if(!prepared_)return 0;
        const double out=filled_==N?ola_[position_]:0;ola_[position_]=0;
        for(std::size_t c=0;c<4;++c)input_[c][position_]=static_cast<float>(std::clamp(clean(x[c]),-8.,8.));
        position_=(position_+1)%N;filled_=std::min(filled_+1,N);
        if(++hop_==H){hop_=0;frame();}
        return static_cast<float>(out);
    }
private:
    void transform(std::array<Complex,N>& x,bool inverse=false) const noexcept {
        for(std::size_t i=0;i<N;++i)if(i<reverse_[i])std::swap(x[i],x[reverse_[i]]);
        for(std::size_t len=2;len<=N;len*=2)for(std::size_t i=0;i<N;i+=len)for(std::size_t j=0;j<len/2;++j){
            const auto w=twiddle_[j*(N/len)];const auto a=x[i+j],b=x[i+j+len/2]*(inverse?std::conj(w):w);x[i+j]=a+b;x[i+j+len/2]=a-b;
        }
        if(inverse)for(auto& z:x)z/=static_cast<double>(N);
    }
    Vector4 fixed(std::size_t k) const noexcept {if(!active_[k])return {{1,0,0,0}};auto a=steer_[k];for(auto& z:a)z*=.25;return a;}
    void frame() noexcept {
        // Angular slew limited to 360 degrees/s; no reset or discontinuous state swap.
        const double step=2*pi*H/rate_;
        const bool moving=std::abs(wrap(desiredAz_-az_))>1e-12||std::abs(desiredEl_-el_)>1e-12;
        if(moving){az_=wrap(az_+std::clamp(wrap(desiredAz_-az_),-step,step));el_+=std::clamp(desiredEl_-el_,-step,step);for(std::size_t k=1;k<H;++k)steer_[k]=steering(p_,az_,el_,k*rate_/N);}
        // Pack two real input planes into each complex FFT, then recover their spectra.
        std::array<std::array<Complex,N>,2>x{};std::array<Complex,N>y{};
        for(std::size_t c=0;c<2;++c){for(std::size_t i=0;i<N;++i){const auto j=(position_+i)%N;x[c][i]=window_[i]*Complex{input_[2*c][j],input_[2*c+1][j]};}transform(x[c]);}
        if(frames_!=std::numeric_limits<std::size_t>::max())++frames_;
        wideMix_+=.2*((wide_?1.:0.)-wideMix_);if(wideMix_<1e-8)wideMix_=0.;
        for(std::size_t k=0;k<B;++k){Vector4 v{};for(std::size_t c=0;c<2;++c){const auto z=x[c][k],mirror=std::conj(x[c][(N-k)%N]);v[2*c]=.5*(z+mirror);v[2*c+1]=Complex{0,-.5}*(z-mirror);}
            if(active_[k]){
                const auto& a=steer_[k];const auto w=fixed(k);auto& r=cov_[k];
                if(filled_==N&&adapt_){for(std::size_t i=0;i<4;++i)for(std::size_t j=i;j<4;++j){r[i][j]=.97*r[i][j]+.03*v[i]*std::conj(v[j]);if(j!=i)r[j][i]=std::conj(r[i][j]);}}
                if(!adapt_){goal_[k]=w;}
                else if(frames_>8&&(frames_+k)%4==0){
                    double trace=0,power=0;for(std::size_t i=0;i<4;++i){trace+=r[i][i].real();for(std::size_t j=0;j<4;++j)power+=std::norm(r[i][j]);}
                    const double purity=trace>1e-20?power/(trace*trace):1.;
                    // A rank-one mixture cannot identify independent interference.
                    // Fall back to fixed steering instead of cancelling the mixture.
                    const double blend=std::clamp((.9995-purity)/.02,0.,1.);
                    goal_[k]=w;
                    if(blend>0){const auto m=mvdr(r,a,.08);if(m.valid&&inner(m.w,m.w).real()<=2.)for(std::size_t c=0;c<4;++c)goal_[k][c]=w[c]+blend*(m.w[c]-w[c]);}
                }
                for(std::size_t c=0;c<4;++c)weights_[k][c]=.8*weights_[k][c]+.2*goal_[k][c];
                const auto response=inner(weights_[k],a);if(std::abs(response)>.5){for(auto& z:weights_[k])z/=std::conj(response);}else weights_[k]=w;
                if(inner(weights_[k],weights_[k]).real()>2.)weights_[k]=w;
            }else if(k>0&&k<H){
                weights_[k]={{1,0,0,0}};if(wideMix_>0){for(std::size_t c=0;c<4;++c)weights_[k][c]=(1-.5*wideMix_)*weights_[k][c]+.125*wideMix_*steer_[k][c];}
            }
            y[k]=inner(weights_[k],v);if(k==0||k==H)y[k]={y[k].real(),0};else y[N-k]=std::conj(y[k]);
        }
        transform(y,true);for(std::size_t i=0;i<N;++i)ola_[(position_+i)%N]+=y[i].real()*window_[i];
    }
    Array4 p_{};double rate_=48000,az_=0,el_=0,desiredAz_=0,desiredEl_=0;
    std::array<std::array<float,N>,4>input_{};std::array<double,N>ola_{},window_{};
    std::array<Matrix4,B>cov_{};std::array<Vector4,B>weights_{},goal_{},steer_{};std::array<bool,B>active_{};
    std::array<std::size_t,N> reverse_{};std::array<Complex,H> twiddle_{};double wideMix_=0.;
    std::size_t position_=0,filled_=0,hop_=0,frames_=0;bool prepared_=false,adapt_=true,wide_=false;
};
} // namespace skellnative::spatial
