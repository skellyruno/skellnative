#include <SkellNative/SpatialAdaptive.h>
#include <cstdlib>
#include <iostream>
using namespace skellnative::spatial;
void check(bool b,const char* s){if(!b){std::cerr<<s<<'\n';std::exit(1);}}
Matrix4 covariance(const Vector4& a,const Vector4& b,double pa,double pb,double noise){
    Matrix4 r{};for(std::size_t i=0;i<4;++i)for(std::size_t j=0;j<4;++j)r[i][j]=pa*a[i]*std::conj(a[j])+pb*b[i]*std::conj(b[j])+(i==j?noise:0);return r;
}
int main(){
    const Array4 p{{{0,0},{.04,0},{0,.04},{.04,.04}}};
    std::array<MusicBin,3> bins{};double worst=0;
    for(std::size_t i=0;i<3;++i){const double hz=1800.+500.*static_cast<double>(i);const auto a=steering(p,-.7,.15,hz),b=steering(p,1.1,.15,hz);const auto r=covariance(a,b,1,.7,.01);const auto e=eigenHermitian(r);
        check(e.valid&&sourceCount(e)==2,"two source count");
        for(std::size_t k=0;k<4;++k)for(std::size_t j=0;j<4;++j){Complex s{};for(std::size_t m=0;m<4;++m)s+=r[j][m]*e.vectors[m][k];worst=std::max(worst,std::abs(s-e.values[k]*e.vectors[j][k]));}
        bins[i]={e,hz,2};const auto w=mvdr(covariance(a,b,0,1,.01),a);
        check(w.valid&&std::abs(inner(w.w,a)-Complex{1,0})<1e-9,"distortionless");
        check(std::abs(inner(w.w,b))<.04,"interferer attenuation");}
    check(worst<1e-9,"eigen residual");auto peaks=scanMusic(p,bins.data(),bins.size(),.15,2);
    check(peaks[0].valid&&peaks[1].valid,"two peaks");
    check((std::abs(peaks[0].azimuth+.7)<.035&&std::abs(peaks[1].azimuth-1.1)<.035)||(std::abs(peaks[1].azimuth+.7)<.035&&std::abs(peaks[0].azimuth-1.1)<.035),"two directions");
    check(!scanMusic({},bins.data(),bins.size(),.15,2)[0].valid,"invalid array");
    auto aliased=bins[0];aliased.hz=12000;check(!scanMusic(p,&aliased,1,.15,2)[0].valid,"alias guard");
    // Two independent phase sequences plus additive deterministic noise in PCM.
    constexpr std::size_t N=512, k=24;constexpr double hz=48000.*k/N;
    Covariance4 pcm;std::array<std::array<float,N>,4> wave{};
    const auto s1=steering(p,-.7,.15,hz),s2=steering(p,1.1,.15,hz);
    unsigned rng=71;
    for(int f=0;f<48;++f){for(std::size_t ch=0;ch<4;++ch)for(std::size_t i=0;i<N;++i){
        rng=1664525u*rng+1013904223u;const double noise=.12*(static_cast<double>(rng>>8)/8388608.-1.);
        wave[ch][i]=static_cast<float>((s1[ch]*std::polar(.4,2*pi*k*i/N+2*pi*f/8)).real()+(s2[ch]*std::polar(.3,2*pi*k*i/N+2*pi*f/3)).real()+noise);}
        check(accumulateBin<N>(pcm,{wave[0].data(),wave[1].data(),wave[2].data(),wave[3].data()},k),"PCM covariance");}
    const auto ep=eigenHermitian(pcm.matrix());check(sourceCount(ep)==2,"PCM two sources");
    const MusicBin pb{ep,hz,2};const auto pp=scanMusic(p,&pb,1,.15,2);
    check(pp[0].valid&&pp[1].valid,"PCM peaks");
    check((std::abs(pp[0].azimuth+.7)<.07&&std::abs(pp[1].azimuth-1.1)<.07)||(std::abs(pp[1].azimuth+.7)<.07&&std::abs(pp[0].azimuth-1.1)<.07),"PCM directions");
    std::cout<<"PCM peak azimuths: "<<pp[0].azimuth<<", "<<pp[1].azimuth<<'\n';
    const auto a=steering(p,0,0,2500);Covariance4 c;
    for(int i=0;i<32;++i){Vector4 x=a;for(auto& z:x)z*=std::polar(1.,i*.3);check(c.add(x),"covariance add");}
    check(sourceCount(eigenHermitian(c.matrix()))==1,"single source");c.reset();check(!eigenHermitian(c.matrix()).valid,"empty");
    const auto iso=eigenHermitian(covariance(a,a,0,0,1));check(sourceCount(iso)==0,"noise only");
    check(!mvdr({},a).valid,"zero covariance");
    std::array<Point3,4> mic{{{0,0,0},{.04,0,0},{0,.04,0},{.04,.04,0}}};auto n=nearField(mic,{1,0,0},48000);check(n.valid&&std::abs(n.arrivals[1]+.04*48000/343)<1e-10&&std::abs(n.relativeGain[1]-1/.96)<1e-10,"near field");check(!nearField(mic,{0,0,0},48000).valid,"near singularity");
    Tracker2 t;std::array<Peak,3> obs{};std::array<Track,2> tracks{};
    for(int i=0;i<20;++i){obs[0]={wrap(3.0+.03*i),1,true};obs[1]={-.9-.02*i,1,true};if(i%2)std::swap(obs[0],obs[1]);tracks=t.update(obs,.1);}
    check(tracks[0].active&&tracks[1].active,"tracking active");check(std::abs(wrap(tracks[0].azimuth-wrap(3+.03*19)))<.05||std::abs(wrap(tracks[1].azimuth-wrap(3+.03*19)))<.05,"wrap tracking");
    for(int i=0;i<5;++i)tracks=t.update({},.1);
    check(!tracks[0].active&&!tracks[1].active,"tracking expiry");
    const auto align=alignment({4.5,.8,.4,true});check(align.valid&&align.leftDelay==5.5&&align.rightDelay==1,"alignment");check(!alignment({64,1,1,true}).valid,"alignment bounds");
    std::cout<<"MUSIC peak azimuths: "<<peaks[0].azimuth<<", "<<peaks[1].azimuth<<"; eigen residual: "<<worst<<'\n';
}
