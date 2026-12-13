#include <SkellNative/RuneGainPilot.h>
#include <chrono>
#include <array>
#include <algorithm>
#include <cstdio>
#include <cmath>
#include <limits>
using namespace skellnative;
template<class G>
double run(const char* label){
    constexpr std::size_t N=4096,repeats=256;
    std::array<float,N> a{},b{},src{};
    for(std::size_t i=0;i<N;++i)src[i]=float(.7*std::sin(double(i)*.031));
    G g;g.setLinear(.83f);
    std::array<double,3> times{};
    double checksum=0;
    for(auto& ns:times){
        double total=0,check=0;
        for(std::size_t j=0;j<repeats;++j){
            a=src;b=src;
            const auto start=std::chrono::steady_clock::now();
            const bool ok=g.process({{a.data(),b.data()},2,N});
            total+=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count();
            if(!ok)return std::numeric_limits<double>::quiet_NaN();
            // Consume all output outside measured interval; no unused lanes.
            for(std::size_t i=0;i<N;++i)check+=double(a[i])*double(i+1)+double(b[i]);
        }
        ns=total/double(N*repeats*2);
        checksum=check;
    }
    std::sort(times.begin(),times.end());
    std::printf("%s: median %.3f ns/sample (4096 frames, stereo, callback+timer; 3 trials); checksum %.9f\n",label,times[1],checksum);
    return checksum;
}
int main(){
    const auto a=run<Gain>("existing float32 DSP");
    const auto b=run<rune_pilot::Gain>("generated binary64 scalar");
    const auto c=run<rune_pilot::VectorGain>("generated binary64 vector");
    const auto d=run<rune_pilot::AudioGain>("generated audio-f32 block");
    return a==b&&b==c&&c==d&&std::isfinite(a)?0:1;
}
