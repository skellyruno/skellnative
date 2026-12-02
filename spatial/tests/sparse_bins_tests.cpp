#include <SkellNative/SparseBins.h>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace skellnative::spatial;
void check(bool ok,const char* msg){if(!ok){std::cerr<<msg<<'\n';std::exit(1);}}
template<std::size_t N> struct Reference {
    using Kernel=SparseBins<N>;
    using Frame=typename Kernel::Frame;
    using Bins=typename Kernel::Bins;
    using Correction=typename Kernel::Correction;
    std::size_t count{};
    std::array<std::array<double,N>,5> re{},im{};
    void prepare(std::size_t n){count=n;for(std::size_t k=0;k<count;++k)for(std::size_t i=0;i<N;++i){const double a=2*3.14159265358979323846*static_cast<double>((k+1)*i)/static_cast<double>(N);re[k][i]=std::cos(a);im[k][i]=std::sin(a);}}
    void analyse(const Frame& x,Bins& b)const {for(std::size_t k=0;k<count;++k)for(std::size_t c=0;c<4;++c){double r=0,j=0;for(std::size_t i=0;i<N;++i){r+=x[c][i]*re[k][i];j-=x[c][i]*im[k][i];}b[k][c]={r,j};}}
    void reconstruct(const std::array<double,N>& x,const Correction& corr,std::array<double,N>& out)const{for(std::size_t i=0;i<N;++i){double y=x[i];for(std::size_t k=0;k<count;++k)y+=(2./static_cast<double>(N))*(corr[k].real()*re[k][i]-corr[k].imag()*im[k][i]);out[i]=y;}}
};
template<std::size_t N> void parity(){
    SparseBins<N> fast;Reference<N> old;typename SparseBins<N>::Frame x{};typename SparseBins<N>::Bins a{},b{};typename SparseBins<N>::Correction ca{},cb{};std::array<double,N> ya{},yb{};unsigned rng=19;double worstDft=0,worstOut=0;
    for(std::size_t count=0;count<=5;++count){fast.prepare(count);old.prepare(count);
        for(int trial=0;trial<100;++trial){for(auto& ch:x)for(std::size_t i=0;i<N;++i){rng=1664525u*rng+1013904223u;ch[i]=std::sin(3.14159265358979323846*(static_cast<double>(i)+.5)/static_cast<double>(N))*(static_cast<double>(rng>>8)/8388608.-1.);}
            if(trial==0)x={};
            if(trial==1){x={};x[0][0]=1;x[1][N/2]=-1;x[2][N-1]=.5;}
            old.analyse(x,a);fast.analyse(x,b);
            for(std::size_t k=0;k<count;++k){ca[k]={};cb[k]={};for(std::size_t c=0;c<4;++c){worstDft=std::max(worstDft,std::abs(a[k][c]-b[k][c]));ca[k]+=.25*a[k][c];cb[k]+=.25*b[k][c];}ca[k]-=a[k][0];cb[k]-=b[k][0];}
            old.reconstruct(x[0],ca,ya);fast.reconstruct(x[0],cb,yb);for(std::size_t i=0;i<N;++i)worstOut=std::max(worstOut,std::abs(ya[i]-yb[i]));
        }
    }
    check(worstDft<1e-10&&worstOut<1e-12,"selected bin parity");std::cout<<"N="<<N<<" max DFT delta="<<worstDft<<" max reconstruction delta="<<worstOut<<'\n';
}
template<class T> double bench(T& k,int frames){
    using K=SparseBins<256>;K::Frame x{};K::Bins b{};K::Correction c{};std::array<double,256> y{};unsigned rng=19;double checksum=0;double elapsed=0;
    for(int j=0;j<frames;++j){for(auto& ch:x)for(auto& v:ch){rng=1664525u*rng+1013904223u;v=static_cast<double>(rng>>8)/8388608.-1.;}
        const auto start=std::chrono::steady_clock::now();k.analyse(x,b);for(std::size_t i=0;i<4;++i)c[i]=.25*(b[i][0]+b[i][1]+b[i][2]+b[i][3])-b[i][0];k.reconstruct(x[0],c,y);elapsed+=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();checksum+=y[static_cast<std::size_t>(j)&255u];}
    check(std::isfinite(checksum),"finite benchmark");std::cout<<" checksum="<<checksum;return elapsed*1e6/frames;
}
int main(int argc,char**){parity<128>();parity<256>();parity<512>();parity<1024>();if(argc>1){Reference<256> a;SparseBins<256> b;a.prepare(4);b.prepare(4);for(int i=0;i<3;++i){const double x=bench(a,30000),y=bench(b,30000);std::cout<<" old us="<<x<<" new us="<<y<<" ratio="<<y/x<<'\n';}}}
