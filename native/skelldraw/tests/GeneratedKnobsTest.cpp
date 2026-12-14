#include <SkellDraw/GeneratedKnobs.h>
#include "GeneratedControls.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstdint>

extern "C" {
struct ForgeEvent { std::uint32_t offset,id; double value; };
void* forge_create(double) noexcept;
void forge_destroy(void*) noexcept;
int forge_parameter_get(void*,std::uint32_t,double*) noexcept;
int forge_automate64(void*,const double* const*,double* const*,unsigned,std::size_t,const ForgeEvent*,unsigned) noexcept;
std::uint32_t forge_parameter_id(unsigned) noexcept;
unsigned forge_parameter_count() noexcept;
}
#define CHECK(x) do { if(!(x)) { std::fprintf(stderr,"failed line %d\n",__LINE__); std::abort(); } } while(false)
// Single-thread test delegate only: emulate host handoff by applying events to
// the actual generated graph. The production controller must enqueue to host.
struct Host {
    void* graph=forge_create(48000);
    std::uint32_t active=0;
    unsigned begins=0,edits=0,ends=0;
    ~Host(){forge_destroy(graph);}
    double get(std::uint32_t id) const noexcept {double n=0;CHECK(forge_parameter_get(graph,id,&n));return n;}
    bool begin(std::uint32_t id) noexcept {if(active)return false;active=id;++begins;return true;}
    bool edit(std::uint32_t id,double value) noexcept {
        if(active!=id)return false;
        ForgeEvent event{0,id,value};++edits;return forge_automate64(graph,nullptr,nullptr,2,0,&event,1)==1;
    }
    void end(std::uint32_t id) noexcept {CHECK(active==id);active=0;++ends;}
};
int main(){
    using namespace forge_generated;
    Host host; CHECK(host.graph);CHECK(forge_parameter_count()==controlCount);
    for(unsigned i=0;i<controlCount;++i)CHECK(forge_parameter_id(i)==controls[i].id);
    {
        skelldraw::GeneratedKnobs<Control,controlCount,Host> knobs(controls,host);
        CHECK(!knobs.begin(controlCount));CHECK(!knobs.drag(10));
        for(std::size_t i=0;i<controlCount;++i){
            const auto id=controls[i].id;CHECK(host.get(id)==controls[i].normalizedDefault);
            CHECK(knobs.begin(i));CHECK(!knobs.begin((i+1)%controlCount));
            CHECK(knobs.drag(10));CHECK(host.get(id)>controls[i].normalizedDefault);knobs.finish();
            CHECK(knobs.wheel(i,-1.f));CHECK(knobs.reset(i));CHECK(host.get(id)==controls[i].normalizedDefault);
        }
        CHECK(knobs.begin(0));CHECK(knobs.drag(10000));CHECK(host.get(controls[0].id)==1.0);
    }
    CHECK(host.active==0&&host.begins==10&&host.ends==10&&host.edits==10);
    std::array<double,32> l{},r{},a{},b{};l.fill(.2);r.fill(.2);
    const double* in[]{l.data(),r.data()};double* out[]{a.data(),b.data()};
    CHECK(forge_automate64(host.graph,in,out,2,l.size(),nullptr,0));
    Host baseline;std::array<double,32> c{},d{};double* other[]{c.data(),d.data()};
    CHECK(forge_automate64(baseline.graph,in,other,2,l.size(),nullptr,0));
    CHECK(std::isfinite(a.back())&&a.back()>c.back());
    std::puts("PASS: generated IDs, SkellDraw drag/wheel/reset, balanced gestures, real DSP response");
}
