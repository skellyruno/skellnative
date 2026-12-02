#pragma once
#include "SpatialMoving.h"
namespace skellnative::spatial {
// R8 opt-in engine: sparse high-rate analysis and reconstruction.
// Same-thread control; no concurrent mutation. No heap or locks.
template<std::size_t N=256> class SpatialR8 {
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
        wideMix_=0.;settle_=0;tonal_=0.;stable_=0;lastPeak_=0;solvePeriod_=static_cast<unsigned>(std::clamp(std::lround(rate/12000.),4L,16L));covAlpha_=1-std::exp(-static_cast<double>(H)/(rate*.25));smooth_=1-std::exp(-static_cast<double>(H)/(rate*.012));fastAlpha_=1-std::exp(-static_cast<double>(H)/(rate*.085));
        updateSteering();for(std::size_t k=0;k<B;++k){active_[k]=k>0&&k<H&&k*rate/N*aperture<=171.5;weights_[k]=goal_[k]=fixed(k);}
        activeCount_=0;
        for(std::size_t k=1;k<H;++k)if(active_[k])++activeCount_;
        if(activeCount_<=sparseLimit)for(std::size_t k=1;k<=activeCount_;++k)for(std::size_t i=0;i<N;++i){
            const double angle=2*pi*k*i/N;
            basisReal_[k-1][i]=std::cos(angle);basisImag_[k-1][i]=std::sin(angle);
        }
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
    void updateSteering() noexcept {
        const auto step=steering(p_,az_,el_,rate_/N);Vector4 phase{{1,1,1,1}};
        steer_[0]=steer_[H]={{1,0,0,0}};
        for(std::size_t k=1;k<H;++k){for(std::size_t c=0;c<4;++c)phase[c]*=step[c];steer_[k]=phase;}
    }
    // Low-frequency active bins are contiguous. When the spatial aperture leaves
    // only a few of them, reconstruct reference plus the exact selected-bin
    // correction; this avoids three full transforms and preserves all other bins.
    void sparseFrame() noexcept {
        std::array<std::array<double,N>,4> x{};
        std::array<Vector4,sparseLimit> bins{};
        std::array<Complex,sparseLimit> correction{};
        for(std::size_t c=0;c<4;++c)for(std::size_t i=0;i<N;++i)x[c][i]=window_[i]*input_[c][(position_+i)%N];
        double totalEnergy=0,peakEnergy=0;std::size_t peakBin=0;
        // Parseval supplies exact total positive-frequency energy (except DC and Nyquist).
        double dc=0,nyquist=0;
        for(std::size_t i=0;i<N;++i){const double v=x[0][i];totalEnergy+=v*v;dc+=v;nyquist+=(i&1)?-v:v;}
        totalEnergy=std::max(0.,.5*(N*totalEnergy-dc*dc-nyquist*nyquist));
        for(std::size_t k=0;k<activeCount_;++k){
            for(std::size_t c=0;c<4;++c){double re=0,im=0;for(std::size_t i=0;i<N;++i){re+=x[c][i]*basisReal_[k][i];im-=x[c][i]*basisImag_[k][i];}bins[k][c]={re,im};}
            const double e=std::norm(bins[k][0]);if(e>peakEnergy){peakEnergy=e;peakBin=k+1;}
        }
        // Tonal fast adaptation only matters inside the usable spatial band.
        // If a dominant peak is outside this band, the sparse engine abstains.
        updateTonal(totalEnergy,peakEnergy,peakBin);
        for(std::size_t k=0;k<activeCount_;++k){updateWeights(k+1,bins[k]);correction[k]=inner(weights_[k+1],bins[k])-bins[k][0];}
        for(std::size_t i=0;i<N;++i){double y=x[0][i];for(std::size_t k=0;k<activeCount_;++k)y+=(2./N)*(correction[k].real()*basisReal_[k][i]-correction[k].imag()*basisImag_[k][i]);ola_[(position_+i)%N]+=y*window_[i];}
    }
    void updateTonal(double totalEnergy,double peakEnergy,std::size_t peakBin) noexcept {
        const double concentration=totalEnergy>1e-20?peakEnergy/totalEnergy:0.;
        if(std::abs(static_cast<int>(peakBin)-static_cast<int>(lastPeak_))<=1&&concentration>.40)stable_=std::min(stable_+1,10000u);else stable_=0;lastPeak_=peakBin;
        const double stableTime=stable_*static_cast<double>(H)/rate_;
        tonal_+=.12*(std::clamp((stableTime-.12)/.10,0.,1.)-tonal_);
    }
    void updateWeights(std::size_t k,const Vector4& v) noexcept {
                const auto& a=steer_[k];const auto w=fixed(k);auto& r=cov_[k];
                if(filled_==N&&adapt_){double alpha=covAlpha_;if(gate_>0){const double e=inner(v,v).real();const double residual=e>1e-20?std::clamp(1-std::norm(inner(a,v))/(4*e),0.,1.):0.;alpha*=.05+.95*residual/(residual+gate_);alpha+=(fastAlpha_-alpha)*tonal_;}for(std::size_t i=0;i<4;++i)for(std::size_t j=i;j<4;++j){r[i][j]=(1-alpha)*r[i][j]+alpha*v[i]*std::conj(v[j]);if(j!=i)r[j][i]=std::conj(r[i][j]);}}
                if(!adapt_){goal_[k]=w;}
                else if(frames_>8&&(frames_+k)%solvePeriod_==0){
                    double trace=0,power=0;for(std::size_t i=0;i<4;++i){trace+=r[i][i].real();for(std::size_t j=0;j<4;++j)power+=std::norm(r[i][j]);}
                    const double purity=trace>1e-20?power/(trace*trace):1.;
                    // A rank-one mixture cannot identify independent interference.
                    // Fall back to fixed steering instead of cancelling the mixture.
                    const double blend=std::clamp((.9995-purity)/.02,0.,1.);
                    goal_[k]=w;
                    if(blend>0){const auto m=mvdr(r,a,load_);if(m.valid&&inner(m.w,m.w).real()<=2.)for(std::size_t c=0;c<4;++c)goal_[k][c]=w[c]+blend*(m.w[c]-w[c]);}
                }
                for(std::size_t c=0;c<4;++c)weights_[k][c]+=(goal_[k][c]-weights_[k][c])*smooth_;
                if(settle_){const auto response=inner(weights_[k],a);if(std::abs(response)>.5){for(auto& z:weights_[k])z/=std::conj(response);}else weights_[k]=w;
                if(inner(weights_[k],weights_[k]).real()>2.)weights_[k]=w;}
    }
    void frame() noexcept {

        // Angular slew limited to 360 degrees/s; no reset or discontinuous state swap.
        const double step=2*pi*H/rate_;
        const bool moving=std::abs(wrap(desiredAz_-az_))>1e-12||std::abs(desiredEl_-el_)>1e-12;
        if(moving){az_=wrap(az_+std::clamp(wrap(desiredAz_-az_),-step,step));el_+=std::clamp(desiredEl_-el_,-step,step);updateSteering();settle_=solvePeriod_+1;}
        if(frames_!=std::numeric_limits<std::size_t>::max())++frames_;
        wideMix_+=.2*((wide_?1.:0.)-wideMix_);if(wideMix_<1e-8)wideMix_=0.;
        if(activeCount_<=sparseLimit&&wideMix_==0.){sparseFrame();if(settle_)--settle_;return;}
        // Pack two real input planes into each complex FFT, then recover their spectra.
        std::array<std::array<Complex,N>,2>x{};std::array<Complex,N>y{};
        for(std::size_t c=0;c<2;++c){for(std::size_t i=0;i<N;++i){const auto j=(position_+i)%N;x[c][i]=window_[i]*Complex{input_[2*c][j],input_[2*c+1][j]};}transform(x[c]);}
        double totalEnergy=0,peakEnergy=0;std::size_t peakBin=0;
        for(std::size_t k=1;k<H;++k){const auto v=.5*(x[0][k]+std::conj(x[0][N-k]));const double e=std::norm(v);totalEnergy+=e;if(e>peakEnergy){peakEnergy=e;peakBin=k;}}
        updateTonal(totalEnergy,peakEnergy,peakBin);
        for(std::size_t k=0;k<B;++k){Vector4 v{};for(std::size_t c=0;c<2;++c){const auto z=x[c][k],mirror=std::conj(x[c][(N-k)%N]);v[2*c]=.5*(z+mirror);v[2*c+1]=Complex{0,-.5}*(z-mirror);}
            if(active_[k]){
                updateWeights(k,v);
            }else if(k>0&&k<H){
                weights_[k]={{1,0,0,0}};if(wideMix_>0){for(std::size_t c=0;c<4;++c)weights_[k][c]=(1-.5*wideMix_)*weights_[k][c]+.125*wideMix_*steer_[k][c];}
            }
            y[k]=inner(weights_[k],v);if(k==0||k==H)y[k]={y[k].real(),0};else y[N-k]=std::conj(y[k]);
        }
        if(settle_)--settle_;
        transform(y,true);for(std::size_t i=0;i<N;++i)ola_[(position_+i)%N]+=y[i].real()*window_[i];
    }
    static constexpr std::size_t sparseLimit=5;
    std::size_t activeCount_{};
    std::array<std::array<double,N>,sparseLimit> basisReal_{},basisImag_{};
    Array4 p_{};double rate_=48000,az_=0,el_=0,desiredAz_=0,desiredEl_=0;
    std::array<std::array<float,N>,4>input_{};std::array<double,N>ola_{},window_{};
    std::array<Matrix4,B>cov_{};std::array<Vector4,B>weights_{},goal_{},steer_{};std::array<bool,B>active_{};
    std::array<std::size_t,N> reverse_{};std::array<Complex,H> twiddle_{};double wideMix_=0.,gate_=.3,load_=.08,covAlpha_=.03,smooth_=.2,fastAlpha_=.03,tonal_=0.;unsigned settle_=0,stable_=0,solvePeriod_=4;std::size_t lastPeak_=0;
    std::size_t position_=0,filled_=0,hop_=0,frames_=0;bool prepared_=false,adapt_=true,wide_=false;
};
} // namespace skellnative::spatial
