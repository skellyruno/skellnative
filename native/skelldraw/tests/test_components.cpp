#include <SkellDraw/Components.h>
#include <cstdlib>
#include <cmath>
#include <limits>
#include <cstdio>

// Keep checks active in Release builds (assert is compiled out under NDEBUG).
#define CHECK(expression) do { if (!(expression)) { \
    std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expression); return EXIT_FAILURE; \
} } while (false)

int main() {
    using namespace skelldraw;
    static_assert(Layout::designWidth==480);
    static_assert(Layout::knob.contains({237,155}));
    static_assert(!Layout::knob.contains({10,10}));
    CHECK(Layout::logical({350,219},700,437).x==240);
    const auto sized=Layout::constrain({0,0,700,300});
    CHECK(sized.width==700 && sized.height==437);
    CHECK(Layout::constrain({0,0,-20,100}).width==400);
    CHECK(Layout::constrain({0,0,10000,100}).width==960);
    CHECK(Knob::drag(0.5f,60)>0.85f);
    CHECK(Knob::reset()==0.5f);
    CHECK(Knob::wheel(0.5f,1.f)>0.5f);
    CHECK(Knob::wheel(0.5f,std::numeric_limits<float>::quiet_NaN())==0.5f);
    CHECK(Knob::drag(0.5f,-10000)==0.f);
    CHECK(Knob::drag(0.5f,10000)==1.f);
    PowerButton power;
    CHECK(power.on && !power.toggle() && power.toggle());
    OutputMeter meter;
    CHECK(meter.level()==0.f);
    CHECK(meter.update(0.8f,0.016f));
    CHECK(std::abs(meter.level()-0.8f)<1e-5f);
    CHECK(meter.update(0.f,0.1f));
    CHECK(meter.level()<0.8f && meter.level()>0.f);
    meter.reset();
    CHECK(meter.level()==0.f);
    meter.update(std::numeric_limits<float>::infinity(),0.1f);
    CHECK(meter.level()==0.f);
    RenderInvalidation inv;
    CHECK(inv.update(0.5f,0.f,true));
    CHECK(!inv.update(0.5f,0.f,true));
    CHECK(inv.update(0.5f,0.5f,true));
    CHECK(inv.update(0.5f,0.5f,false));
    std::puts("PASS: SkellDraw portable layout, knob, power, meter, redraw semantics");
    return 0;
}
