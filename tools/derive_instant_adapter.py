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
    (dest/'Controller.cpp').write_text(c,encoding='utf-8')
if __name__=='__main__':emit(Path(sys.argv[1]),Path(sys.argv[2]))
