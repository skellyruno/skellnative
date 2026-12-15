"""Derive the bounded dynamic adapter from the existing tested host/UI source."""
from pathlib import Path
import sys
def replace(s,a,b):
    if s.count(a)!=1:raise ValueError('Reviewed adapter changed: '+a)
    return s.replace(a,b)
def emit(source,dest):
    dest.mkdir(parents=True,exist_ok=True)
    p=(source/'Processor.cpp').read_text()
    p=replace(p,'#include "GeneratedControls.h"\n#include "GeneratedIdentity.h"','#include "InstantContract.h"\n#define FORGE_HYBRID_LAYOUT 1')
    a=p.index('static DECLARE_UID(kProcessor');b=p.index('using Values=Codec::Values;',a)
    p=p[:a]+'using Codec=InstantCodec;\n'+p[b:]
    p=replace(p,'    Values v{};for(std::size_t i=0;i<controlCount;++i)v[i]=controls[i].normalizedDefault;return v;','    return initialTargets;')
    p=replace(p,'setControllerClass(FUID::fromTUID(kController));','setControllerClass(forgeController);')
    p=p.replace('std::array<bool,controlCount>','std::array<bool,capacity>').replace('std::array<ForgeEvent,controlCount>','std::array<ForgeEvent,capacity>').replace('static_cast<unsigned>(initial.size())','controlCount').replace('forgehost::Snapshot<controlCount>','forgehost::Snapshot<capacity>')
    (dest/'Processor.cpp').write_text(p,encoding='utf-8')
    c=(source/'Controller.cpp').read_text()
    c=replace(c,'#include "GeneratedControls.h"\n#include "GeneratedIdentity.h"\n#ifdef FORGE_HYBRID_LAYOUT\n#include "HybridLayout.h"\n#endif','#include "InstantContract.h"\n#define FORGE_HYBRID_LAYOUT 1\n#define FORGE_GENERIC_LAYOUT 1')
    c=replace(c,'using Codec=forgehost::State<controlCount>;','using Codec=InstantCodec;')
    c=replace(c,'for(const auto& c:controls)parameters.addParameter(new GeneratedParameter(c));return kResultOk;','for(unsigned i=0;i<controlCount;++i){parameters.addParameter(new GeneratedParameter(controls[i]));setParamNormalized(controls[i].id,initialTargets[i]);}return kResultOk;')
    c=c.replace('GeneratedKnobs<Control,controlCount,Delegate>','GeneratedKnobs<Control,capacity,Delegate>').replace('std::array<double,controlCount>','std::array<double,capacity>').replace('g<modules;++g','g<modules();++g')
    # Catalog-only paint changes. The shared static editors and unknown
    # generated identities retain their verified existing appearance.
    c=replace(c,'const COLORREF green=RGB(141,255,68),muted=RGB(142,157,143),white=RGB(241,246,240);',
        'const COLORREF green=forgeCatalogStyle==1?RGB(255,177,71):forgeCatalogStyle==2?RGB(255,105,98):forgeCatalogStyle==3?RGB(106,224,199):forgeCatalogStyle==4?RGB(173,157,255):forgeCatalogStyle==5?RGB(101,183,255):RGB(141,255,68),muted=RGB(142,157,143),white=RGB(241,246,240);')
    c=replace(c,'labels_.draw(dc,L"SKELL FORGE",26,FW_BOLD,20,14,280,38,white,DT_LEFT);',
        'labels_.draw(dc,forgeCatalogStyle==1?L"EMBER":forgeCatalogStyle==2?L"STRIKE":forgeCatalogStyle==3?L"GHOST":forgeCatalogStyle==4?L"VEIL":forgeCatalogStyle==5?L"GRASP":L"SKELL FORGE",26,FW_BOLD,20,14,280,38,white,DT_LEFT);')
    c=replace(c,'labels_.draw(dc,L"GENERATED / DEV",12,FW_NORMAL,W-200,18,180,30,green,DT_RIGHT);',
        'labels_.draw(dc,forgeCatalogStyle?L"SKELL FORGE / DEV":L"GENERATED / DEV",12,FW_NORMAL,W-200,18,180,30,green,DT_RIGHT);')
    c=replace(c,'fill(dc,x,y,panelWidth,190,RGB(19,25,22));',
        'fill(dc,x,y,panelWidth,190,forgeCatalogStyle==1?RGB(29,24,18):forgeCatalogStyle==2?RGB(29,21,21):forgeCatalogStyle==3?RGB(17,28,27):forgeCatalogStyle==4?RGB(25,23,33):forgeCatalogStyle==5?RGB(18,25,34):RGB(19,25,22));')
    c=replace(c,'fill(dc,x,y,panelWidth,31,RGB(30,39,33));',
        'fill(dc,x,y,panelWidth,31,forgeCatalogStyle==1?RGB(53,39,24):forgeCatalogStyle==2?RGB(50,30,30):forgeCatalogStyle==3?RGB(25,47,43):forgeCatalogStyle==4?RGB(40,34,58):forgeCatalogStyle==5?RGB(26,43,62):RGB(30,39,33));')
    c=replace(c,'if(std::strcmp(p.unit,"ratio")==0)std::swprintf(value,64,L"%.0f%%",physical*100.);',
        'if(std::strcmp(p.unit,"ratio")==0)std::swprintf(value,64,L"%.0f%%",physical*100.);\n        else if(std::strcmp(p.unit,"%")==0)std::swprintf(value,64,L"%.0f%%",physical);\n        else if(std::strcmp(p.unit,"x")==0)std::swprintf(value,64,L"%.2fx",physical);\n        else if(std::strcmp(p.unit,"ms")==0)std::swprintf(value,64,physical>=10.?L"%.0f ms":L"%.2f ms",physical);')
    # Cached GDI pens must use the same accent as the actual panel.
    c=replace(c,'Editor::Editor(Controller& c):owner_(c),delegate_{c},knobs_(controls,delegate_){',
        'Editor::Editor(Controller& c):owner_(c),delegate_{c},knobs_(controls,delegate_),pens_(forgeCatalogStyle==1?RGB(255,177,71):forgeCatalogStyle==2?RGB(255,105,98):forgeCatalogStyle==3?RGB(106,224,199):forgeCatalogStyle==4?RGB(173,157,255):forgeCatalogStyle==5?RGB(101,183,255):RGB(141,255,68)){')
    c=replace(c,'physical>=10.?L"%.0f ms":L"%.2f ms"','physical>=10.?L"%.1f ms":L"%.2f ms"')
    c=replace(c,'if(p.logarithmic&&physical>=1000)std::swprintf(value,64,L"%.2f kHz",physical/1000.);',
        'if(std::strcmp(p.unit,"Hz")==0&&physical>=1000)std::swprintf(value,64,L"%.2f kHz",physical/1000.);\n        else if(std::strcmp(p.unit,"Hz")==0)std::swprintf(value,64,L"%.0f Hz",physical);')
    c=replace(c,'else std::swprintf(value,64,L"%.2f %ls",physical,unit);',
        'else if(std::strcmp(p.unit,"dB")==0)std::swprintf(value,64,L"%+.1f dB",physical);\n        else std::swprintf(value,64,L"%.2f %ls",physical,unit);')
    (dest/'Controller.cpp').write_text(c,encoding='utf-8')
if __name__=='__main__':emit(Path(sys.argv[1]),Path(sys.argv[2]))
