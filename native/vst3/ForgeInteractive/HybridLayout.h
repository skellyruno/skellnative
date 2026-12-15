#pragma once
#include "GeneratedControls.h"
#include "GeneratedIdentity.h"
namespace forge_layout {
#if defined(FORGE_GENERIC_LAYOUT)
inline constexpr unsigned moduleCount=sizeof(forgeModules)/sizeof(forgeModules[0]);
static_assert(moduleCount>=1&&moduleCount<=6&&forge_generated::controlCount<=24);
inline constexpr int columns=moduleCount<3?moduleCount:3,rows=(moduleCount+columns-1)/columns;
inline constexpr int W=30+390*columns,H=320+200*(rows-1),panelWidth=380,pitchX=390,half=45;
inline constexpr float knobScale=.48f;
#elif defined(FORGE_LIVE_LAYOUT)
static_assert(forge_generated::controlCount==21);
inline constexpr int W=1200,H=520,half=45;
inline constexpr float knobScale=.48f;
#else
static_assert(forge_generated::controlCount==13);
inline constexpr int W=980,H=520,columns=2,panelWidth=460,pitchX=480,half=55;
inline constexpr float knobScale=.62f;
#endif
// Bring captions down toward their actual controls, leaving clearance for the
// larger hybrid knobs. Shared logical coordinates scale with the viewport.
inline constexpr int captionY=knobScale>.5f?105:109,captionHeight=17;
static_assert(captionY>=100&&captionY+captionHeight<=173-45);
inline constexpr unsigned modules=sizeof(forgeModules)/sizeof(forgeModules[0]);
constexpr unsigned moduleOf(unsigned slot){
    for(unsigned i=0;i<modules;++i)if(slot>=forgeModules[i].first&&slot<forgeModules[i].first+forgeModules[i].count)return i;
    return modules;
}
#ifdef FORGE_LIVE_LAYOUT
static_assert(modules==7);
inline constexpr int panelWidths[]{380,380,380,190,380,280,280};
inline constexpr int panelXs[]{20,410,800,20,220,610,900};
constexpr int panelWidthAt(unsigned g){return panelWidths[g];}
constexpr int panelX(unsigned g){return panelXs[g];}
constexpr int panelY(unsigned g){return g<3?68:268;}
#else
constexpr int panelWidthAt(unsigned){return panelWidth;}
constexpr int panelX(unsigned g){return 20+pitchX*static_cast<int>(g%columns);}
constexpr int panelY(unsigned g){return 68+200*static_cast<int>(g/columns);}
#endif
constexpr int center(unsigned slot){
    const auto g=moduleOf(slot);const auto& m=forgeModules[g];
    return panelX(g)+panelWidthAt(g)*static_cast<int>(2*(slot-m.first)+1)/static_cast<int>(2*m.count);
}
constexpr int rowY(unsigned slot){return panelY(moduleOf(slot))-68;}
constexpr bool valid(){
    unsigned next=0;
    for(unsigned g=0;g<modules;++g){
        if(forgeModules[g].first!=next||forgeModules[g].count==0||forgeModules[g].count>4||
           panelX(g)+panelWidthAt(g)>W||panelY(g)+190>H-42)return false;
        for(unsigned i=next+1;i<next+forgeModules[g].count;++i)
            if(center(i)-center(i-1)<2*half)return false;
        if(center(next)-half<panelX(g)||center(next+forgeModules[g].count-1)+half>panelX(g)+panelWidthAt(g))return false;
        for(unsigned j=0;j<g;++j)
            if(panelY(j)==panelY(g)&&panelX(j)<panelX(g)+panelWidthAt(g)&&panelX(g)<panelX(j)+panelWidthAt(j))return false;
        next+=forgeModules[g].count;
    }
    return next==forge_generated::controlCount;
}
static_assert(valid(),"Generated modules overlap, exceed the viewport or omit a control");
}
