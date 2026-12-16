#pragma once
// Validate host-buffer geometry without dereferencing, allocating or locking.
// Valid memory lifetime/extent is still the host's responsibility.
#include <cstddef>
#include <cstdint>
#include <limits>
namespace forgehost {
struct ByteSpan { std::uintptr_t first{},last{}; };
template<class T> bool byteSpan(const T* p,std::size_t n,ByteSpan& out) noexcept {
    if(!n){out={};return true;}
    if(!p)return false;
    const auto start=reinterpret_cast<std::uintptr_t>(p);
    if(start%alignof(T)||n>(std::numeric_limits<std::uintptr_t>::max()-start)/sizeof(T))return false;
    out={start,start+n*sizeof(T)};return true;
}
inline bool overlap(ByteSpan a,ByteSpan b) noexcept {
    return a.first<a.last&&b.first<b.last&&a.first<b.last&&b.first<a.last;
}
template<class T> bool stereoBuffers(const T* const* in,T* const* out,std::size_t n) noexcept {
    if(!n)return true;
    if(!in||!out)return false;
    ByteSpan a{},b{},c{},d{};
    if(!byteSpan(in[0],n,a)||!byteSpan(in[1],n,b)||!byteSpan(out[0],n,c)||!byteSpan(out[1],n,d))return false;
    // Inputs may share read-only storage. Each output must be disjoint from
    // both other-channel spans, and may alias its own input only exactly.
    return !overlap(c,d)&&!overlap(a,d)&&!overlap(b,c)&&
        (in[0]==out[0]||!overlap(a,c))&&(in[1]==out[1]||!overlap(b,d));
}
}
