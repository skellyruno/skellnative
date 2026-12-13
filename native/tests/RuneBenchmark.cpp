#include <SkellNative/RuneGainPilot.h>
#include <chrono>
#include <array>
#include <cstdio>
#include <cmath>
using namespace skellnative;
template<class G>
double run(const char* label){
    constexpr std::size_t N=4096, repeats=256;
    std::array<float,N> a{},b{},src{};
    for(std::size_t i=0;i<N;++i)src[i]=float(.7*std::sin(double(i)*.031));
    G g;g.setLinear(.83f);
    double checksum=0;
    const auto start=std::chrono::steady_clock::now();
    for(std::size_t j=0;j<repeats;++j){
        a=src;b=src;
        if(!g.process({{a.data(),b.data()},2,N}))return -1;
        checksum+=a[j%N]+b[(j*3)%N];
    }
    const auto ns=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count();
    std::printf("%s: %.3f ns/sample including buffer restore; checksum %.9f\n",label,ns/double(N*repeats*2),checksum);
    return checksum;
}
int main(){
    const auto a=run<Gain>("existing float32 DSP");
    const auto b=run<rune_pilot::Gain>("generated scalar");
    const auto c=run<rune_pilot::VectorGain>("generated vector");
    return a==b&&b==c&&std::isfinite(a)?0:1;
}
