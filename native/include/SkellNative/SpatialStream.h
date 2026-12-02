#pragma once
#include "SpatialAdaptive.h"
namespace skellnative::spatial {
// Streaming mono reconstruction, 50% overlap, sine analysis/synthesis windows.
// Fixed target. External noise-only gate must be true for the entire FFT frame.
// No heap/locks. Call prepare/reset only when processing is stopped.
template<std::size_t N=256> class SpatialStream {
    static_assert(N>=128 && N<=1024 && !(N&(N-1)), "bounded power of two");
    static constexpr std::size_t H=N/2, B=H+1;
public:
    static constexpr std::size_t latency=N;
    bool prepare(const Array4& p,double az,double el,double rate) noexcept {
        if(!std::isfinite(rate)||rate<8000||rate>192000||!std::isfinite(az)||!std::isfinite(el)||std::abs(el)>pi/2)return false;
        double aperture=0;
        for(auto a:p)for(auto b:p){const double d=std::hypot(a.x-b.x,a.y-b.y);if(!std::isfinite(d)||d>10)return false;aperture=std::max(aperture,d);}
        if(aperture<.001)return false;
        for(std::size_t k=0;k<B;++k){const double hz=k*rate/N;
            active_[k]=k>0&&k<H&&hz*aperture<=343*.5;
            target_[k]=active_[k]?steering(p,az,el,hz):Vector4{{1,0,0,0}};
        }
        reset();return true;
    }
    void reset() noexcept {
        input_={};ola_={};noise_={};cov_={};position_=0;filled_=0;hop_=0;updates_=0;
        for(std::size_t i=0;i<N;++i)window_[i]=std::sin(pi*(i+.5)/N);
        for(std::size_t k=0;k<B;++k){weights_[k]={};if(active_[k])for(std::size_t c=0;c<4;++c)weights_[k][c]=target_[k][c]*.25;else weights_[k][0]=1;}
    }
    SpatialStream() noexcept {reset();}
    unsigned updates() const noexcept {return updates_;}
    float process(const std::array<float,4>& x,bool noiseOnly=false) noexcept {
        const double out=filled_==N?ola_[position_]:0.;ola_[position_]=0;
        for(std::size_t c=0;c<4;++c)input_[c][position_]=static_cast<float>(clean(x[c]));
        noise_[position_]=noiseOnly;position_=(position_+1)%N;filled_=std::min(filled_+1,N);
        if(++hop_==H){hop_=0;frame();}
        return static_cast<float>(std::clamp(out,-static_cast<double>(std::numeric_limits<float>::max()),static_cast<double>(std::numeric_limits<float>::max())));
    }
private:
    void frame() noexcept {
        std::array<std::array<Complex,N>,4> x{};std::array<Complex,N> y{};
        for(std::size_t c=0;c<4;++c){for(std::size_t i=0;i<N;++i)x[c][i]=window_[i]*input_[c][(position_+i)%N];fft(x[c]);}
        const bool learn=filled_==N&&std::all_of(noise_.begin(),noise_.end(),[](bool v){return v;});
        if(learn&&updates_<1000000000u)++updates_;
        for(std::size_t k=0;k<B;++k){Vector4 v{};for(std::size_t c=0;c<4;++c)v[c]=x[c][k];
            if(active_[k]&&learn){auto& r=cov_[k];for(std::size_t i=0;i<4;++i)for(std::size_t j=0;j<4;++j)r[i][j]=.94*r[i][j]+.06*v[i]*std::conj(v[j]);
                const auto w=mvdr(r,target_[k],.03);
                if(w.valid&&inner(w.w,w.w).real()<=4.)for(std::size_t c=0;c<4;++c)weights_[k][c]=.85*weights_[k][c]+.15*w.w[c];
            }
            y[k]=inner(weights_[k],v);if(k==0||k==H)y[k]={y[k].real(),0};else y[N-k]=std::conj(y[k]);
        }
        fft(y,true);for(std::size_t i=0;i<N;++i)ola_[(position_+i)%N]+=y[i].real()*window_[i];
    }
    std::array<std::array<float,N>,4> input_{};std::array<double,N> ola_{},window_{};std::array<bool,N> noise_{};
    std::array<Matrix4,B> cov_{};std::array<Vector4,B> target_{},weights_{};std::array<bool,B> active_{};
    std::size_t position_{},filled_{},hop_{};unsigned updates_{};
};
// 3D steering on calibrated geometry. No implicit elevation inference from stereo.
inline Vector4 steering3(const std::array<Point3,4>& p,double az,double el,double hz) noexcept {
    if(!std::isfinite(az)||!std::isfinite(el)||!std::isfinite(hz)||hz<=0||hz>96000)return {};
    Vector4 a{};for(std::size_t i=0;i<4;++i){const double x=p[i].x-p[0].x,y=p[i].y-p[0].y,z=p[i].z-p[0].z;
        if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||std::abs(x)>10||std::abs(y)>10||std::abs(z)>10)return {};
        a[i]=std::polar(1.,2*pi*hz*(std::cos(el)*(x*std::cos(az)+y*std::sin(az))+z*std::sin(el))/343.);}
    return a;
}
struct Peak3 {double azimuth{},elevation{},score{};bool valid{};};
inline Peak3 scan3(const std::array<Point3,4>& p,const MusicBin* bins,std::size_t count) noexcept {
    if(!bins||!count||count>16)return {};
    // Noncoplanar array required to distinguish both hemispheres.
    const Point3 a{p[1].x-p[0].x,p[1].y-p[0].y,p[1].z-p[0].z},b{p[2].x-p[0].x,p[2].y-p[0].y,p[2].z-p[0].z},c{p[3].x-p[0].x,p[3].y-p[0].y,p[3].z-p[0].z};
    const double det=a.x*(b.y*c.z-b.z*c.y)-a.y*(b.x*c.z-b.z*c.x)+a.z*(b.x*c.y-b.y*c.x);
    double aperture=0;for(auto u:p)for(auto v:p){double d=std::hypot(std::hypot(u.x-v.x,u.y-v.y),u.z-v.z);if(!std::isfinite(d)||d>10)return {};aperture=std::max(aperture,d);}
    if(aperture<.001||!std::isfinite(det)||std::abs(det)<1e-3*aperture*aperture*aperture)return {};
    // Bounded log MUSIC aggregation: less sensitive to one extremely sharp bin.
    std::array<bool,16> use{};unsigned used=0;for(std::size_t i=0;i<count;++i){const auto& b0=bins[i];use[i]=b0.eig.valid&&b0.sources>=1&&b0.sources<=3&&sourceCount(b0.eig)>=b0.sources&&std::isfinite(b0.hz)&&b0.hz>0&&b0.hz*aperture<=171.5;if(use[i])++used;}if(!used)return {};
    const auto score=[&](double az,double el){double s=0;for(std::size_t i=0;i<count;++i)if(use[i])s+=std::log(std::max(1.,music(bins[i].eig,steering3(p,az,el,bins[i].hz),bins[i].sources)));return s/used;};
    Peak3 best{};double low=1e9;
    for(int e=-90;e<=90;e+=5)for(int a0=-180;a0<180;a0+=5){const double az=a0*pi/180,el=e*pi/180,s=score(az,el);low=std::min(low,s);if(s>best.score)best={az,el,s,true};}
    if(!best.valid||best.score-low<.5)return {};
    const auto coarse=best;for(int e=-5;e<=5;++e)for(int a0=-5;a0<=5;++a0){const double az=wrap(coarse.azimuth+a0*pi/180),el=std::clamp(coarse.elevation+e*pi/180,-pi/2,pi/2),s=score(az,el);if(s>best.score)best={az,el,s,true};}
    return best;
}
} // namespace skellnative::spatial
