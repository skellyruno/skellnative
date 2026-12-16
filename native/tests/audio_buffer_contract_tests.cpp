#include "AudioBufferContract.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do { if(!(x)) {std::fprintf(stderr,"failed %d\n",__LINE__);std::abort();} } while(false)
template<class T> void check(){
    std::array<T,128> mem{};
    const T* in[2]{mem.data(),mem.data()+32};T* out[2]{mem.data()+64,mem.data()+96};
    auto valid=[&]{return forgehost::stereoBuffers(in,out,16);};
    CHECK(valid());out[0]=mem.data();out[1]=mem.data()+32;CHECK(valid());
    out[0]=mem.data()+1;CHECK(!valid());out[0]=mem.data()+64;out[1]=mem.data()+65;CHECK(!valid());
    out[1]=mem.data()+96;out[0]=mem.data()+33;CHECK(!valid());
    out[0]=mem.data()+64;in[1]=in[0];CHECK(valid());out[0]=mem.data();CHECK(!valid());
    out[0]=mem.data()+64;in[1]=nullptr;CHECK(!valid());in[1]=mem.data()+32;out[1]=nullptr;CHECK(!valid());
    CHECK(forgehost::stereoBuffers<T>(nullptr,nullptr,0));
    forgehost::ByteSpan span{};
    CHECK(!forgehost::byteSpan(reinterpret_cast<const T*>(std::uintptr_t(1)),16,span));
    CHECK(!forgehost::byteSpan(mem.data(),std::numeric_limits<std::size_t>::max(),span));
}
int main(){check<float>();check<double>();std::puts("PASS: float/double in-place, overlap, alignment and arithmetic-overflow contracts");}
