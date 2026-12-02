#include <SkellNative/SpatialSpectral.h>
#include <cstdint>
#include <iostream>
#include <cstdlib>
#include <chrono>
using namespace skellnative::spatial;
void check(bool b,const char* s){if(!b){std::cerr<<s<<'\n';std::exit(1);}}
float noise(std::uint32_t& r){r=r*1664525u+1013904223u;return static_cast<float>(r>>8)/8388608.f-1;}
int main(){
    std::array<float,1024> a{},b{},z{};std::uint32_t rng=47;
    for(auto& v:a)v=noise(rng);
    for(int lag:{-27,-7,0,9,28}){
        for(int i=0;i<1024;++i){const int j=i-lag;b[static_cast<std::size_t>(i)]=(j>=0&&j<1024?.55f*a[static_cast<std::size_t>(j)]:0)+.25f*noise(rng);}
        auto g=gccPhat(a.data(),b.data(),a.size(),32);
        check(g.valid&&std::abs(g.samples-lag)<.15,"noisy GCC-PHAT");
    }
    check(!gccPhat(a.data(),z.data(),a.size(),32).valid,"silence");
    for(auto& v:b)v=noise(rng);
    check(!gccPhat(a.data(),b.data(),a.size(),32).valid,"independent noise");
    StereoBands<512> bands;
    for(int frame=0;frame<12;++frame){for(std::size_t i=0;i<512;++i){a[i]=static_cast<float>(std::sin(2*pi*8*i/512));b[i]=-.5f*a[i];}check(bands.add(a.data(),b.data()),"band add");}
    auto band=bands.band(48000,500,1000);
    check(band.valid&&band.coherence>.999&&std::abs(std::abs(band.phase)-pi)<1e-9&&std::abs(band.balance+.6)<1e-6,"spectral antiphase");
    bands.reset();check(!bands.band(48000,500,1000).valid,"reset");
    FractionalDelay linear;CubicDelay cubic;double e1=0,e2=0;
    for(int i=0;i<8192;++i){const float v=static_cast<float>(std::sin(.9*i));const double x=linear.process(v,3.5),y=cubic.process(v,3.5),ref=std::sin(.9*(i-3.5));if(i>128){e1+=(x-ref)*(x-ref);e2+=(y-ref)*(y-ref);}}
    check(e2<.1*e1,"cubic interpolation improvement");
    Beamformer4 beam;check(beam.prepare({0,2,4,6}),"beam prepare");
    double err=0,raw=0;for(int i=0;i<1024;++i){std::array<float,4> x{};for(int j=0;j<4;++j)x[static_cast<std::size_t>(j)]=i>=2*j?a[static_cast<std::size_t>(i-2*j)]:0;const double y=beam.process(x);const double ref=i>=7?a[static_cast<std::size_t>(i-7)]:0;err+=std::abs(y-ref);raw+=std::abs(.25*(x[0]+x[1]+x[2]+x[3])-ref);}
    check(err<1e-5&&raw>1,"beam alignment");check(!beam.prepare({0,0,0,64}),"beam range");
    const auto start=std::chrono::steady_clock::now();double sink=0;for(int i=0;i<200;++i)sink+=gccPhat(a.data(),b.data(),a.size(),32).samples;
    std::cout<<"Cubic/linear error power ratio: "<<e2/e1<<"; GCC-PHAT mean us: "<<std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/200<<"; checksum "<<sink<<"\n";
}
