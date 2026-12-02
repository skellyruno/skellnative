#pragma once
#include "SpatialSpectral.h"

namespace skellnative::spatial {
using Vector4 = std::array<Complex,4>;
using Matrix4 = std::array<Vector4,4>;
using Array4 = std::array<Point,4>;
inline bool finite(Complex z) noexcept { return std::isfinite(z.real())&&std::isfinite(z.imag()); }
inline Complex inner(const Vector4& a,const Vector4& b) noexcept {
    Complex s{};for(std::size_t i=0;i<4;++i)s+=std::conj(a[i])*b[i];return s;
}
inline Vector4 steering(const Array4& p,double az,double el,double hz,double speed=343.) noexcept {
    Vector4 a{};
    if(!std::isfinite(az)||!std::isfinite(el)||!std::isfinite(hz)||hz<=0||hz>96000||!std::isfinite(speed)||speed<300||speed>380)return a;
    for(std::size_t i=0;i<4;++i){const double x=p[i].x-p[0].x,y=p[i].y-p[0].y;
        if(!std::isfinite(x)||!std::isfinite(y)||std::abs(x)>10||std::abs(y)>10)return {};
        a[i]=std::polar(1.,2*pi*hz*std::cos(el)*(x*std::cos(az)+y*std::sin(az))/speed);}
    return a;
}
struct Point3 {double x{},y{},z{};};
struct NearField {std::array<double,4> arrivals{},relativeGain{};bool valid{};};
inline NearField nearField(const std::array<Point3,4>& p,Point3 source,double rate,double speed=343.) noexcept {
    NearField r;std::array<double,4> d{};
    if(!std::isfinite(rate)||rate<8000||rate>384000||!std::isfinite(speed)||speed<300||speed>380)return r;
    for(std::size_t i=0;i<4;++i){d[i]=std::hypot(std::hypot(p[i].x-source.x,p[i].y-source.y),p[i].z-source.z);if(!std::isfinite(d[i])||d[i]<.01||d[i]>1000)return r;}
    for(std::size_t i=0;i<4;++i){r.arrivals[i]=(d[i]-d[0])*rate/speed;r.relativeGain[i]=d[0]/d[i];}r.valid=true;return r;
}
class Covariance4 {
public:
    void reset() noexcept {sum_={};count_=0;}
    bool add(const Vector4& x) noexcept {
        if(count_>=65536)return false;
        for(auto z:x)if(!finite(z)||std::abs(z)>1e100)return false;
        for(std::size_t i=0;i<4;++i)for(std::size_t j=0;j<4;++j)sum_[i][j]+=x[i]*std::conj(x[j]);
        ++count_;return true;
    }
    Matrix4 matrix() const noexcept {auto r=sum_;if(count_)for(auto& row:r)for(auto& z:row)z/=count_;return r;}
    unsigned count() const noexcept {return count_;}
private:Matrix4 sum_{};unsigned count_{};
};
struct Eigen4 {std::array<double,4> values{};Matrix4 vectors{};bool valid{};};
// Complex Hermitian Jacobi: columns of vectors are orthonormal eigenvectors,
// descending eigenvalues. Scale first to keep rotations numerically bounded.
inline Eigen4 eigenHermitian(Matrix4 h) noexcept {
    Eigen4 out;double scale=0;
    for(const auto& row:h)for(auto z:row){if(!finite(z))return out;scale=std::max(scale,std::abs(z));}
    if(!std::isfinite(scale)||scale<=1e-30)return out;
    for(std::size_t i=0;i<4;++i){out.vectors[i][i]=1;for(std::size_t j=0;j<4;++j){if(std::abs(h[i][j]/scale-std::conj(h[j][i]/scale))>1e-9)return {};}}
    for(auto& row:h)for(auto& z:row)z/=scale;
    for(int sweep=0;sweep<24;++sweep){
        for(std::size_t p=0;p<4;++p)for(std::size_t q=p+1;q<4;++q){
            const double mag=std::abs(h[p][q]);if(mag<1e-14)continue;
            const Complex phase=h[p][q]/mag;
            const double theta=.5*std::atan2(2*mag,h[q][q].real()-h[p][p].real());
            const double c=std::cos(theta),s=std::sin(theta);
            for(std::size_t i=0;i<4;++i){auto a=h[i][p],b=h[i][q];h[i][p]=c*a-s*std::conj(phase)*b;h[i][q]=s*phase*a+c*b;
                a=out.vectors[i][p];b=out.vectors[i][q];out.vectors[i][p]=c*a-s*std::conj(phase)*b;out.vectors[i][q]=s*phase*a+c*b;}
            for(std::size_t j=0;j<4;++j){const auto a=h[p][j],b=h[q][j];h[p][j]=c*a-s*phase*b;h[q][j]=s*std::conj(phase)*a+c*b;}
        }
    }
    for(std::size_t i=0;i<4;++i){for(std::size_t j=0;j<4;++j)if(i!=j&&std::abs(h[i][j])>1e-8)return {};out.values[i]=h[i][i].real()*scale;if(!std::isfinite(out.values[i])||out.values[i]<-1e-8*scale)return {};}
    for(std::size_t i=0;i<4;++i)for(std::size_t j=i+1;j<4;++j)if(out.values[j]>out.values[i]){std::swap(out.values[i],out.values[j]);for(auto& row:out.vectors)std::swap(row[i],row[j]);}
    out.valid=true;return out;
}
// Conservative eigengap heuristic, not calibrated source-count probability.
inline unsigned sourceCount(const Eigen4& e) noexcept {
    if(!e.valid||e.values[0]<=0)return 0;
    const double floor=std::max(e.values[3],e.values[0]*1e-9);
    unsigned n=0;while(n<3&&e.values[n]>6*floor)++n;return n;
}
inline double music(const Eigen4& e,const Vector4& a,unsigned sources) noexcept {
    if(!e.valid||sources<1||sources>3)return 0;
    const double energy=inner(a,a).real();if(!std::isfinite(energy)||energy<1e-12)return 0;
    double residual=0;for(std::size_t k=sources;k<4;++k){Complex v{};for(std::size_t i=0;i<4;++i)v+=std::conj(e.vectors[i][k])*a[i];residual+=std::norm(v);}
    return 1./std::max(1e-5,residual/energy);
}
// Caller supplies N real PCM samples per mic; selected positive FFT bin.
// Worker-only; repeat across independent windows before taking eigenspectrum.
template<std::size_t N=512> bool accumulateBin(Covariance4& c,const std::array<const float*,4>& input,std::size_t bin) noexcept {
    static_assert(N>=128&&N<=2048&&!(N&(N-1)),"bounded FFT");
    if(bin==0||bin>=N/2)return false;
    Vector4 x{};
    for(std::size_t ch=0;ch<4;++ch){if(!input[ch])return false;std::array<Complex,N> y{};
        for(std::size_t i=0;i<N;++i)y[i]=clean(input[ch][i])*(.5-.5*std::cos(2*pi*i/(N-1)));
        fft(y);x[ch]=y[bin]/static_cast<double>(N);}
    return c.add(x);
}
struct MusicBin {Eigen4 eig{};double hz{};unsigned sources{};};
struct Peak {double azimuth{},score{};bool valid{};};
inline double wrap(double x) noexcept {return std::remainder(x,2*pi);}
// Incoherent broadband MUSIC, normalized per bin, fixed elevation. Circular grid
// and nonmaximum suppression. Upper/lower hemisphere and alias ambiguity remain.
inline std::array<Peak,3> scanMusic(const Array4& p,const MusicBin* bins,std::size_t count,double el,unsigned wanted) noexcept {
    std::array<Peak,3> peaks{};if(!bins||!count||count>16||wanted<1||wanted>3||!std::isfinite(el))return peaks;
    double xx=0,xy=0,yy=0,spacing=0;
    for(std::size_t i=0;i<4;++i){const double x=p[i].x-p[0].x,y=p[i].y-p[0].y;
        if(!std::isfinite(x)||!std::isfinite(y))return peaks;
        xx+=x*x;xy+=x*y;yy+=y*y;
        for(std::size_t j=0;j<i;++j)spacing=std::max(spacing,std::hypot(p[i].x-p[j].x,p[i].y-p[j].y));}
    if(xx<1e-10||yy<1e-10||xx*yy-xy*xy<1e-6*xx*yy||std::abs(el)>pi/2-.03)return peaks;
    std::array<double,360> score{},tmp{};unsigned used=0;
    for(std::size_t b=0;b<count;++b){const auto& bin=bins[b];if(!std::isfinite(bin.hz)||bin.hz<=0||bin.hz*spacing>343*.5||!bin.eig.valid||bin.sources<1||bin.sources>3||sourceCount(bin.eig)<bin.sources)continue;
        double max=0;for(std::size_t i=0;i<360;++i){tmp[i]=music(bin.eig,steering(p,(static_cast<double>(i)-180)*pi/180,el,bin.hz),bin.sources);max=std::max(max,tmp[i]);}
        if(max<=0)continue;
        for(std::size_t i=0;i<360;++i)score[i]+=tmp[i]/max;
        ++used;
    }
    if(!used)return peaks;
    const auto limits=std::minmax_element(score.begin(),score.end());
    if(*limits.second<1.5* *limits.first)return peaks;
    tmp=score;
    for(std::size_t i=0;i<360;++i)if(tmp[i]<=tmp[(i+359)%360]||tmp[i]<tmp[(i+1)%360])score[i]=0;
    for(unsigned k=0;k<wanted;++k){const auto it=std::max_element(score.begin(),score.end());const auto i=static_cast<std::size_t>(it-score.begin());if(*it<.2*used)break;
        peaks[k]={(static_cast<double>(i)-180)*pi/180,*it/used,true};
        for(int d=-12;d<=12;++d)score[static_cast<std::size_t>((static_cast<int>(i)+d+360)%360)]=0;
    }return peaks;
}
// Diagonally loaded MVDR, worker-side weight solve. y = w^H x.
struct Weights {Vector4 w{};bool valid{};};
inline Weights mvdr(Matrix4 r,const Vector4& a,double loading=.01) noexcept {
    if(!std::isfinite(loading)||loading<1e-6||loading>1)return {};
    double scale=0;for(std::size_t i=0;i<4;++i){if(!finite(a[i])||!finite(r[i][i]))return {};scale=std::max(scale,r[i][i].real());}
    if(scale<=1e-30||!std::isfinite(scale))return {};
    for(const auto& row:r)for(auto z:row)if(!finite(z))return {};
    for(std::size_t i=0;i<4;++i)for(std::size_t j=0;j<4;++j)if(std::abs(r[i][j]/scale-std::conj(r[j][i]/scale))>1e-8)return {};
    Matrix4 l{};
    for(std::size_t i=0;i<4;++i)for(std::size_t j=0;j<=i;++j){Complex s=r[i][j]/scale;if(i==j)s+=loading;for(std::size_t k=0;k<j;++k)s-=l[i][k]*std::conj(l[j][k]);
        if(i==j){if(s.real()<=1e-12||!finite(s))return {};l[i][j]=std::sqrt(s.real());}else l[i][j]=s/l[j][j];}
    Vector4 x{},v{};for(std::size_t i=0;i<4;++i){auto s=a[i];for(std::size_t j=0;j<i;++j)s-=l[i][j]*v[j];v[i]=s/l[i][i];}
    for(int i=3;i>=0;--i){const auto k=static_cast<std::size_t>(i);auto s=v[k];for(std::size_t j=k+1;j<4;++j)s-=std::conj(l[j][k])*x[j];x[k]=s/l[k][k];}
    const double den=inner(a,x).real();if(!std::isfinite(den)||den<=1e-12)return {};
    for(auto& z:x){z/=den;if(!finite(z)||std::abs(z)>100)return {};}
    return {x,true};
}
struct Track {double azimuth{},velocity{};unsigned missed{};bool active{};};
// Two tracks, circular nearest-prediction assignment with exhaustive pairing.
class Tracker2 {
public:
    std::array<Track,2> update(const std::array<Peak,3>& p,double dt) noexcept {
        if(!std::isfinite(dt)||dt<=0||dt>1)return tracks_;
        std::array<double,2> pred{};for(std::size_t i=0;i<2;++i)pred[i]=wrap(tracks_[i].azimuth+tracks_[i].velocity*dt);
        int bestA=-1,bestB=-1;double best=1e9;
        for(int a=-1;a<3;++a)for(int b=-1;b<3;++b){if(a>=0&&a==b)continue;double cost=0;bool ok=true;const int ix[2]={a,b};
            for(std::size_t i=0;i<2;++i){const int j=ix[i];if(j<0){cost+=tracks_[i].active?.55:.35;continue;}const auto& q=p[static_cast<std::size_t>(j)];if(!q.valid||!std::isfinite(q.azimuth)||!std::isfinite(q.score)||q.score<.2){ok=false;break;}const double d=tracks_[i].active?std::abs(wrap(q.azimuth-pred[i])):.3;if(d>.65){ok=false;break;}cost+=d;}
            if(ok&&cost<best){best=cost;bestA=a;bestB=b;}}
        const int ix[2]={bestA,bestB};for(std::size_t i=0;i<2;++i){auto& t=tracks_[i];if(ix[i]<0){if(t.active){t.azimuth=pred[i];if(++t.missed>4)t={};}continue;}
            const double a=wrap(p[static_cast<std::size_t>(ix[i])].azimuth);if(!t.active){t={a,0,0,true};continue;}
            const double err=wrap(a-pred[i]);t.azimuth=wrap(pred[i]+.75*err);t.velocity=std::clamp(t.velocity+.25*err/dt,-8.,8.);t.missed=0;}
        return tracks_;
    }
    void reset() noexcept {tracks_={};}
private:std::array<Track,2> tracks_{};
};
// Conservative stereo alignment proposal; no implicit polarity inversion or audio mutation.
struct Alignment {double leftDelay{},rightDelay{};bool valid{};};
inline Alignment alignment(const Lag& lag) noexcept {
    if(!lag.valid||!std::isfinite(lag.samples)||std::abs(lag.samples)>63)return {};
    return {1+std::max(0.,lag.samples),1+std::max(0.,-lag.samples),true};
}
} // namespace skellnative::spatial
