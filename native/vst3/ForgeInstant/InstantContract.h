#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include "InteractiveContract.h"
#include "VisualLayout.h"
extern forge_visual::Layout forgeVisual;
#include "pluginterfaces/base/funknown.h"
namespace forge_generated {
inline constexpr unsigned capacity=24;
struct Control{std::uint32_t id;const char* key;const char* title;const char* unit;double low,high,initial,normalizedDefault;bool logarithmic;};
extern Control controls[capacity];
extern unsigned controlCount;
extern std::array<double,capacity> initialTargets;
}
struct ForgeModule { const wchar_t* title; unsigned first,count; };
extern ForgeModule forgeModules[6];
extern unsigned forgeModuleCount;
extern bool forgeUnified;
extern unsigned forgeCatalogStyle;
inline constexpr std::uint32_t forgeMeterId=0x7fff0061u;
double forge_meter_value(void*) noexcept;
extern std::array<unsigned char,32> forgeFingerprint;
extern Steinberg::FUID forgeProcessor,forgeController;
extern std::string forgeName;
bool loadForgeContract() noexcept;
namespace forge_layout {
inline constexpr int half=45,captionY=109,captionHeight=17;
inline constexpr float knobScale=.48f;
extern int W,H;
inline unsigned modules() noexcept{return forgeModuleCount;}
inline unsigned moduleOf(unsigned slot) noexcept{
    for(unsigned i=0;i<modules();++i)if(slot>=forgeModules[i].first&&slot<forgeModules[i].first+forgeModules[i].count)return i;
    return 0;
}
inline int columns() noexcept{return std::min(3u,modules());}
inline int panelWidthAt(unsigned) noexcept{return forgeUnified?480:380;}
inline int panelX(unsigned g) noexcept{return 20+(panelWidthAt(g)+10)*static_cast<int>(g%columns());}
inline int panelY(unsigned g) noexcept{return 68+200*static_cast<int>(g/columns());}
inline int center(unsigned slot) noexcept{
    const auto g=moduleOf(slot);const auto& m=forgeModules[g];
    return panelX(g)+panelWidthAt(g)*static_cast<int>(2*(slot-m.first)+1)/static_cast<int>(2*m.count);
}
inline int rowY(unsigned slot) noexcept{return panelY(moduleOf(slot))-68;}
}
// The existing atomic mailbox has a fixed capacity; the serialized state
// remains precisely 32+8*N bytes, with unused slots always zero.
struct InstantCodec {
    using Fixed=forgehost::State<forge_generated::capacity>;
    using Values=Fixed::Values;
    struct Bytes:Fixed::Bytes {std::size_t size()const noexcept{return 32+8*forge_generated::controlCount;}};
    static Bytes encode(const Values& v,const std::array<unsigned char,32>& fp)noexcept{
        Bytes b{};static_cast<Fixed::Bytes&>(b)=Fixed::encode(v,fp);return b;
    }
    static bool decode(const Bytes& b,const std::array<unsigned char,32>& fp,Values& v)noexcept{
        return Fixed::decode(static_cast<const Fixed::Bytes&>(b),fp,v);
    }
};
