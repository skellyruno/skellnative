#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>
extern "C" {
struct ForgeHybridEvent {std::uint32_t offset,id;double value;};
void* forge_host_create(double,std::size_t) noexcept;
void forge_host_destroy(void*) noexcept;
unsigned forge_host_latency(void*) noexcept;
int forge_host_process32(void*,const float* const*,float* const*,std::size_t,const ForgeHybridEvent*,unsigned) noexcept;
int forge_host_process64(void*,const double* const*,double* const*,std::size_t,const ForgeHybridEvent*,unsigned) noexcept;
}
inline void forge_destroy(void* p) noexcept {forge_host_destroy(p);}
template<class T> inline int forge_bridge(void* p,const T* const* in,T* const* out,unsigned channels,
    std::size_t frames,const ForgeEvent* events,unsigned n) noexcept {
    if(channels!=2||n>4096||(!events&&n))return 0;
    // Copy between distinct ABI types, not a type-punning reinterpret_cast.
    // Bounded stack storage; no audio-thread heap allocation.
    std::array<ForgeHybridEvent,4096> converted;
    for(unsigned i=0;i<n;++i)converted[i]={events[i].offset,events[i].id,events[i].value};
    if constexpr(std::is_same_v<T,float>)return forge_host_process32(p,in,out,frames,converted.data(),n);
    else return forge_host_process64(p,in,out,frames,converted.data(),n);
}
inline int forge_automate32(void* p,const float* const* i,float* const* o,unsigned c,std::size_t n,const ForgeEvent* e,unsigned k) noexcept {
    return forge_bridge(p,i,o,c,n,e,k);
}
inline int forge_automate64(void* p,const double* const* i,double* const* o,unsigned c,std::size_t n,const ForgeEvent* e,unsigned k) noexcept {
    return forge_bridge(p,i,o,c,n,e,k);
}
