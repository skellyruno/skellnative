#pragma once
#include "SpatialStream.h"
namespace skellnative::spatial {
// R5 opt-in streaming engine. Same-thread target control; no concurrent mutation.
// Blind mixture covariance (MPDR) rather than a guessed voice/noise gate.
template<std::size_t N=256> class MovingSpatial {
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
        for(std::size_t i=0;i<N;++i)window_[i]=std::sin(pi*(i+.5)/N);
        for(std::size_t k=0;k<B;++k){active_[k]=k>0&&k<H&&k*rate/N*aperture<=171.5;weights_[k]=fixed(k);}
        prepared_=true;return true;
    }
    bool target(double az,double el) noexcept {if(!std::isfinite(az)||!std::isfinite(el)||std::abs(el)>pi/2)return false;desiredAz_=wrap(az);desiredEl_=el;return true;}
    void adaptive(bool on) noexcept {adapt_=on;}
    float process(const std::array<float,4>& x) noexcept {
        if(!prepared_)return 0;
        const double out=filled_==N?ola_[position_]:0;ola_[position_]=0;
        for(std::size_t c=0;c<4;++c)input_[c][position_]=static_cast<float>(std::clamp(clean(x[c]),-8.,8.));
        position_=(position_+1)%N;filled_=std::min(filled_+1,N);
        if(++hop_==H){hop_=0;frame();}
        return static_cast<float>(out);
    }
private:
    Vector4 fixed(std::size_t k) const noexcept {if(!active_[k])return {{1,0,0,0}};auto a=steering(p_,az_,el_,k*rate_/N);for(auto& z:a)z*=.25;return a;}
    void frame() noexcept {
        // Angular slew limited to 360 degrees/s; no reset or discontinuous state swap.
        const double step=2*pi*H/rate_;
        az_=wrap(az_+std::clamp(wrap(desiredAz_-az_),-step,step));el_+=std::clamp(desiredEl_-el_,-step,step);
        std::array<std::array<Complex,N>,4>x{};std::array<Complex,N>y{};
        for(std::size_t c=0;c<4;++c){for(std::size_t i=0;i<N;++i)x[c][i]=window_[i]*input_[c][(position_+i)%N];fft(x[c]);}
        ++frames_;
        for(std::size_t k=0;k<B;++k){Vector4 v{};for(std::size_t c=0;c<4;++c)v[c]=x[c][k];
            if(active_[k]){
                auto a=steering(p_,az_,el_,k*rate_/N);auto w=fixed(k);auto& r=cov_[k];
                if(filled_==N){for(std::size_t i=0;i<4;++i)for(std::size_t j=0;j<4;++j)r[i][j]=.97*r[i][j]+.03*v[i]*std::conj(v[j]);}
                if(adapt_&&frames_>8){auto m=mvdr(r,a,.04);if(m.valid&&inner(m.w,m.w).real()<=2.)w=m.w;}
                for(std::size_t c=0;c<4;++c)weights_[k][c]=.8*weights_[k][c]+.2*w[c];
                // Restore distortionless constraint after smoothing moving weights.
                const auto response=inner(weights_[k],a);if(std::abs(response)>.5){for(auto& z:weights_[k])z/=std::conj(response);}else weights_[k]=w;
                if(inner(weights_[k],weights_[k]).real()>2.)weights_[k]=fixed(k);
            }
            y[k]=inner(weights_[k],v);if(k==0||k==H)y[k]={y[k].real(),0};else y[N-k]=std::conj(y[k]);
        }
        fft(y,true);for(std::size_t i=0;i<N;++i)ola_[(position_+i)%N]+=y[i].real()*window_[i];
    }
    Array4 p_{};double rate_=48000,az_=0,el_=0,desiredAz_=0,desiredEl_=0;
    std::array<std::array<float,N>,4>input_{};std::array<double,N>ola_{},window_{};
    std::array<Matrix4,B>cov_{};std::array<Vector4,B>weights_{};std::array<bool,B>active_{};
    std::size_t position_=0,filled_=0,hop_=0,frames_=0;bool prepared_=false,adapt_=true;
};
// Spherical angular distance, stable across the azimuth seam and poles.
inline double separation3(const Peak3& a,const Peak3& b) noexcept {
    return std::acos(std::clamp(std::sin(a.elevation)*std::sin(b.elevation)+std::cos(a.elevation)*std::cos(b.elevation)*std::cos(a.azimuth-b.azimuth),-1.,1.));
}
// Full-sphere multi-peak MUSIC. Median-resistant log aggregation plus local peak
// detection and angular NMS. Worker only. Requires noncoplanar calibrated geometry.
inline std::array<Peak3,3> scanMultiple3(const std::array<Point3,4>& p,const MusicBin* bins,std::size_t count,unsigned wanted) noexcept {
    std::array<Peak3,3> out{};if(!bins||!count||count>16||wanted<1||wanted>3)return out;
    const auto first=scan3(p,bins,count);if(!first.valid)return out;
    double aperture=0;for(auto a:p)for(auto b:p)aperture=std::max(aperture,std::hypot(std::hypot(a.x-b.x,a.y-b.y),a.z-b.z));
    const auto score=[&](double az,double el){std::array<double,16> q{};std::size_t n=0;for(std::size_t i=0;i<count;++i){const auto& b=bins[i];if(b.eig.valid&&b.sources>=1&&b.sources<=3&&sourceCount(b.eig)>=b.sources&&std::isfinite(b.hz)&&b.hz>0&&b.hz*aperture<=171.5)q[n++]=std::log(std::max(1.,music(b.eig,steering3(p,az,el,b.hz),b.sources)));}if(!n)return 0.;std::sort(q.begin(),q.begin()+static_cast<std::ptrdiff_t>(n));double s=0;const std::size_t trim=n>=5?1:0;for(std::size_t i=trim;i<n-trim;++i)s+=q[i];return s/(n-2*trim);};
    constexpr int A=72,E=37;std::array<double,A*E> grid{};const auto at=[&](int a,int e){return grid[static_cast<std::size_t>(e*A+(a+A)%A)];};
    for(int e=0;e<E;++e)for(int a=0;a<A;++a)grid[static_cast<std::size_t>(e*A+a)]=score((a*5-180)*pi/180,(e*5-90)*pi/180);
    double strongest=0;for(unsigned k=0;k<wanted;++k){Peak3 best{};
        for(int e=0;e<E;++e)for(int a=0;a<A;++a){const double s=at(a,e);if(s<=best.score)continue;bool local=true;for(int de=-1;de<=1;++de)for(int da=-1;da<=1;++da)if(e+de>=0&&e+de<E&&at(a+da,e+de)>s)local=false;if(!local)continue;
            Peak3 candidate{(a*5-180)*pi/180,(e*5-90)*pi/180,s,true};bool far=true;for(unsigned j=0;j<k;++j)if(separation3(candidate,out[j])<20*pi/180)far=false;if(far)best=candidate;}
        if(!best.valid)break;
        auto coarse=best;for(int e=-5;e<=5;++e)for(int a=-5;a<=5;++a){Peak3 q{wrap(coarse.azimuth+a*pi/180),std::clamp(coarse.elevation+e*pi/180,-pi/2,pi/2),0,true};q.score=score(q.azimuth,q.elevation);bool far=true;for(unsigned j=0;j<k;++j)if(separation3(q,out[j])<20*pi/180)far=false;if(far&&q.score>best.score)best=q;}
        if(k==0)strongest=best.score;
        if(best.score<strongest*.60)break;
        out[k]=best;
    }return out;
}
} // namespace skellnative::spatial
