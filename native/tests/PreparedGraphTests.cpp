#include "PreparedGraph.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <new>

// Link with exact Forge-generated DSP; no Steinberg SDK required.
extern "C" void* forge_create(double) noexcept;
extern "C" void forge_destroy(void*) noexcept;
extern "C" int forge_process_planar32(void*, const float* const*, float* const*, unsigned, std::size_t) noexcept;
extern "C" int forge_process_planar64(void*, const double* const*, double* const*, unsigned, std::size_t) noexcept;

static bool audioActive = false;
void* operator new(std::size_t n) {
    if (audioActive) std::abort();
    if (auto* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n) { return ::operator new(n); }
void operator delete(void* p) noexcept { if (audioActive) std::abort(); std::free(p); }
void operator delete[](void* p) noexcept { ::operator delete(p); }
void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }
void operator delete[](void* p, std::size_t) noexcept { ::operator delete(p); }

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "failed line %d\n", __LINE__); return 1; } } while (false)

int main() {
    using namespace skellnative;
    GeneratedGraphApi api{1, forge_create, forge_destroy, forge_process_planar32, forge_process_planar64};
    PreparedGraph graph;
    CHECK(!graph.ready());
    CHECK(!graph.prepare(api, 48000, 1, 64)); // fixture stereo only
    CHECK(graph.prepare(api, 48000, 2, 64));
    auto bad = api;
    bad.version = 2;
    CHECK(!graph.prepare(bad, 48000, 2, 64));
    CHECK(graph.ready());
    std::array<float,64> l{},r{},ol{},orr{};
    std::array<double,64> dl{},dr{},dol{},dorr{};
    const float* in[]{l.data(),r.data()}; float* out[]{ol.data(),orr.data()};
    const double* din[]{dl.data(),dr.data()}; double* dout[]{dol.data(),dorr.data()};
    for (int i=0;i<64;++i) { l[i]=float(std::sin(i*.1)); dl[i]=l[i]; }
    for (int trial=0;trial<1000;++trial) {
        audioActive=true;
        CHECK(graph.process(in,out,2,64));
        CHECK(graph.process(din,dout,2,64));
        CHECK(!graph.process(in,out,2,65));
        CHECK(!graph.process(in,out,1,64));
        CHECK(graph.process(static_cast<const float* const*>(nullptr),static_cast<float* const*>(nullptr),2,0));
        audioActive=false;
        for(int i=0;i<64;++i) { CHECK(std::isfinite(ol[i]) && std::isfinite(dol[i])); CHECK(orr[i]==0 && dorr[i]==0); }
    }
    CHECK(!graph.prepare(api,48000,1,64));
    CHECK(graph.ready());
    graph.release();
    CHECK(!graph.ready());
    CHECK(!graph.process(in,out,2,64));
    std::puts("PASS: generated graph adapter, 2000 process calls, lifecycle and bounds");
}
