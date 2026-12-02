#include <SkellNative/SpatialStream.h>
#include <fstream>
#include <iostream>
#include <chrono>
#include <cstdlib>
using namespace skellnative::spatial;
// Offline consumer harness. Input is interleaved native-endian float32 x4.
// Fifth float per record is a caller-supplied noise-only flag (0 or 1).
int main(int argc,char** argv){
    if(argc!=4){std::cerr<<"usage: recording_probe input.f32 output.f32 sample_rate\n";return 1;}
    const double rate=std::atof(argv[3]);const Array4 p{{{0,0},{.04,0},{0,.04},{.04,.04}}};
    SpatialStream<> s;if(!s.prepare(p,0,0,rate))return 2;
    std::ifstream in(argv[1],std::ios::binary);std::ofstream out(argv[2],std::ios::binary);if(!in||!out)return 3;
    std::array<float,5> row{};std::size_t n=0;double worst=0;const auto start=std::chrono::steady_clock::now();auto block=start;
    while(in.read(reinterpret_cast<char*>(row.data()),sizeof(row))){const float y=s.process({row[0],row[1],row[2],row[3]},row[4]>.5f);out.write(reinterpret_cast<const char*>(&y),sizeof(y));++n;if(n%128==0){const auto now=std::chrono::steady_clock::now();worst=std::max(worst,std::chrono::duration<double>(now-block).count());block=now;}}
    if(in.gcount()!=0||!in.eof()||!out)return 4;
    std::cout<<"samples="<<n<<" elapsed_s="<<std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()<<" worst_128_io_ms="<<worst*1000<<" updates="<<s.updates()<<'\n';
}
