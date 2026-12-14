#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

extern "C" { struct ForgeEvent { std::uint32_t offset; std::uint32_t id; double value; }; }
namespace forgehost {
using Event = ForgeEvent;
inline bool valid(double v) noexcept { return std::isfinite(v)&&v>=0.&&v<=1.; }
// Bounded storage. Sort equal-offset events by arrival order; no heap or host calls.
template<std::size_t N> class Events {
    struct Entry { Event event; std::size_t ordinal; };
    std::array<Entry,N> entries_{};
    std::array<Event,N> sorted_{};
    std::size_t size_=0;
public:
    void clear() noexcept { size_=0; }
    bool add(Event e,std::size_t frames) noexcept {
        if(size_==N||e.offset>frames||!valid(e.value)||!e.id) return false;
        entries_[size_]={e,size_}; ++size_; return true;
    }
    const Event* sort() noexcept {
        std::sort(entries_.begin(),entries_.begin()+size_,[](const Entry& a,const Entry& b){
            return a.event.offset==b.event.offset?a.ordinal<b.ordinal:a.event.offset<b.event.offset;
        });
        for(std::size_t i=0;i<size_;++i) sorted_[i]=entries_[i].event;
        return sorted_.data();
    }
    unsigned count() const noexcept { return static_cast<unsigned>(size_); }
};
// Single writer per mailbox; writers are serialized externally. Readers try
// once, never wait in the callback. All words are atomic, so rejected reads
// are data-race-free. Sequential consistency deliberately avoids subtle fences.
template<std::size_t N> class Snapshot {
    static_assert(std::atomic<double>::is_always_lock_free);
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
    std::atomic<std::uint64_t> version_{0};
    std::array<std::atomic<double>,N> values_{};
public:
    std::uint64_t publish(const std::array<double,N>& v) noexcept {
        version_.fetch_add(1);
        for(std::size_t i=0;i<N;++i) values_[i].store(v[i]);
        return version_.fetch_add(1)+1;
    }
    bool read(std::array<double,N>& v,std::uint64_t& version) const noexcept {
        const auto before=version_.load(); if(before&1u) return false;
        std::array<double,N> tmp{};
        for(std::size_t i=0;i<N;++i) tmp[i]=values_[i].load();
        if(version_.load()!=before) return false;
        v=tmp; version=before; return true;
    }
};
template<std::size_t N> struct State {
    static_assert(sizeof(double)==8&&std::numeric_limits<double>::is_iec559);
    using Values=std::array<double,N>;
    using Bytes=std::array<unsigned char,32+8*N>;
    static Bytes encode(const Values& v,const std::array<unsigned char,32>& fingerprint) noexcept {
        Bytes bytes{};std::copy(fingerprint.begin(),fingerprint.end(),bytes.begin());
        for(std::size_t i=0;i<N;++i) {std::uint64_t bits=0;std::memcpy(&bits,&v[i],8);
            for(unsigned b=0;b<8;++b) bytes[32+8*i+b]=static_cast<unsigned char>(bits>>(8*b));}
        return bytes;
    }
    static bool decode(const Bytes& bytes,const std::array<unsigned char,32>& fingerprint,Values& out) noexcept {
        if(!std::equal(fingerprint.begin(),fingerprint.end(),bytes.begin())) return false;
        Values v{};
        for(std::size_t i=0;i<N;++i) {std::uint64_t bits=0;
            for(unsigned b=0;b<8;++b) bits|=std::uint64_t(bytes[32+8*i+b])<<(8*b);
            std::memcpy(&v[i],&bits,8);if(!valid(v[i])) return false;}
        out=v;return true;
    }
};
} // namespace forgehost
