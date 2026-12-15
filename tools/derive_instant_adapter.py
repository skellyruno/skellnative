"""Derive the bounded dynamic adapter from the existing tested host/UI source."""
from pathlib import Path
from derive_visual_editor import transform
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
    p=replace(p,'        if(restore)applied_.store(version);\n        return kResultOk;\n    }\nprivate:',
        '''        if(restore)applied_.store(version);
        if(forgeCatalogStyle==6&&frames&&!inactive&&data.outputParameterChanges){
            int32 index=0;
            if(auto* queue=data.outputParameterChanges->addParameterData(forgeMeterId,index)){
                int32 point=0;
                queue->addPoint(static_cast<int32>(frames-1),forge_meter_value(graph_),point);
            }
        }
        return kResultOk;
    }
private:''')
    (dest/'Processor.cpp').write_text(p,encoding='utf-8')
    c=(source/'Controller.cpp').read_text()
    c=replace(c,'#include "GeneratedControls.h"\n#include "GeneratedIdentity.h"\n#ifdef FORGE_HYBRID_LAYOUT\n#include "HybridLayout.h"\n#endif','#include "InstantContract.h"\n#define FORGE_HYBRID_LAYOUT 1\n#define FORGE_GENERIC_LAYOUT 1')
    c=replace(c,'using Codec=forgehost::State<controlCount>;','using Codec=InstantCodec;')
    c=replace(c,'for(const auto& c:controls)parameters.addParameter(new GeneratedParameter(c));return kResultOk;','for(unsigned i=0;i<controlCount;++i){parameters.addParameter(new GeneratedParameter(controls[i]));setParamNormalized(controls[i].id,initialTargets[i]);}return kResultOk;')
    c=c.replace('GeneratedKnobs<Control,controlCount,Delegate>','GeneratedKnobs<Control,capacity,Delegate>').replace('std::array<double,controlCount>','std::array<double,capacity>').replace('g<modules;++g','g<modules();++g')
    # Catalog-only paint changes. The shared static editors and unknown
    # generated identities retain their verified existing appearance.
    c=replace(c,'const COLORREF green=RGB(141,255,68),muted=RGB(142,157,143),white=RGB(241,246,240);',
        'const COLORREF green=forgeCatalogStyle==1?RGB(255,177,71):forgeCatalogStyle==2?RGB(255,105,98):forgeCatalogStyle==3?RGB(106,224,199):forgeCatalogStyle==4?RGB(173,157,255):forgeCatalogStyle==5?RGB(101,183,255):forgeCatalogStyle==6?RGB(113,214,255):RGB(141,255,68),muted=RGB(142,157,143),white=RGB(241,246,240);')
    c=replace(c,'labels_.draw(dc,L"SKELL FORGE",26,FW_BOLD,20,14,280,38,white,DT_LEFT);',
        'labels_.draw(dc,forgeCatalogStyle==1?L"EMBER":forgeCatalogStyle==2?L"STRIKE":forgeCatalogStyle==3?L"GHOST":forgeCatalogStyle==4?L"VEIL":forgeCatalogStyle==5?L"GRASP":forgeCatalogStyle==6?L"GRASP PRO":L"SKELL FORGE",26,FW_BOLD,20,14,280,38,white,DT_LEFT);')
    c=replace(c,'labels_.draw(dc,L"GENERATED / DEV",12,FW_NORMAL,W-200,18,180,30,green,DT_RIGHT);',
        'labels_.draw(dc,forgeCatalogStyle?L"SKELL FORGE / DEV":L"GENERATED / DEV",12,FW_NORMAL,W-200,18,180,30,green,DT_RIGHT);')
    c=replace(c,'fill(dc,x,y,panelWidth,190,RGB(19,25,22));',
        'fill(dc,x,y,panelWidth,190,forgeCatalogStyle==1?RGB(29,24,18):forgeCatalogStyle==2?RGB(29,21,21):forgeCatalogStyle==3?RGB(17,28,27):forgeCatalogStyle==4?RGB(25,23,33):forgeCatalogStyle==5?RGB(18,25,34):forgeCatalogStyle==6?RGB(17,28,36):RGB(19,25,22));')
    c=replace(c,'fill(dc,x,y,panelWidth,31,RGB(30,39,33));',
        'fill(dc,x,y,panelWidth,31,forgeCatalogStyle==1?RGB(53,39,24):forgeCatalogStyle==2?RGB(50,30,30):forgeCatalogStyle==3?RGB(25,47,43):forgeCatalogStyle==4?RGB(40,34,58):forgeCatalogStyle==5?RGB(26,43,62):forgeCatalogStyle==6?RGB(25,49,66):RGB(30,39,33));')
    c=replace(c,'if(std::strcmp(p.unit,"ratio")==0)std::swprintf(value,64,L"%.0f%%",physical*100.);',
        'if(std::strcmp(p.unit,"ratio")==0)std::swprintf(value,64,L"%.0f%%",physical*100.);\n        else if(std::strcmp(p.unit,"%")==0)std::swprintf(value,64,L"%.0f%%",physical);\n        else if(std::strcmp(p.unit,"x")==0)std::swprintf(value,64,forgeCatalogStyle==6&&i==1?L"%.2f:1":L"%.2fx",physical);\n        else if(std::strcmp(p.unit,"ms")==0)std::swprintf(value,64,physical>=10.?L"%.0f ms":L"%.2f ms",physical);')
    # Cached GDI pens must use the same accent as the actual panel.
    c=replace(c,'Editor::Editor(Controller& c):owner_(c),delegate_{c},knobs_(controls,delegate_){',
        'Editor::Editor(Controller& c):owner_(c),delegate_{c},knobs_(controls,delegate_),pens_(forgeCatalogStyle==1?RGB(255,177,71):forgeCatalogStyle==2?RGB(255,105,98):forgeCatalogStyle==3?RGB(106,224,199):forgeCatalogStyle==4?RGB(173,157,255):forgeCatalogStyle==5?RGB(101,183,255):forgeCatalogStyle==6?RGB(113,214,255):RGB(141,255,68)){')
    c=replace(c,'physical>=10.?L"%.0f ms":L"%.2f ms"','physical>=10.?L"%.1f ms":L"%.2f ms"')
    c=replace(c,'if(p.logarithmic&&physical>=1000)std::swprintf(value,64,L"%.2f kHz",physical/1000.);',
        'if(std::strcmp(p.unit,"Hz")==0&&physical>=1000)std::swprintf(value,64,L"%.2f kHz",physical/1000.);\n        else if(std::strcmp(p.unit,"Hz")==0)std::swprintf(value,64,L"%.0f Hz",physical);')
    c=replace(c,'else std::swprintf(value,64,L"%.2f %ls",physical,unit);',
        'else if(std::strcmp(p.unit,"dB")==0)std::swprintf(value,64,L"%+.1f dB",physical);\n        else std::swprintf(value,64,L"%.2f %ls",physical,unit);')
    c=replace(c,'explicit GeneratedParameter(const Control& c):c_(c) {','explicit GeneratedParameter(const Control& c,bool meter=false):c_(c) {')
    c=replace(c,'info.id=c.id;info.flags=ParameterInfo::kCanAutomate;info.stepCount=0;',
        'info.id=c.id;info.flags=meter?ParameterInfo::kIsReadOnly:ParameterInfo::kCanAutomate;info.stepCount=0;')
    c=replace(c,'setParamNormalized(controls[i].id,initialTargets[i]);}return kResultOk;',
        '''setParamNormalized(controls[i].id,initialTargets[i]);}
        if(forgeCatalogStyle==6){
            static const Control meter{forgeMeterId,"gain-reduction","Gain Reduction","dB",0.,30.,0.,0.,false};
            parameters.addParameter(new GeneratedParameter(meter,true));
        }
        return kResultOk;''')
    c=replace(c,'case WM_TIMER:if(w==17){for(unsigned i=0;',
        'case WM_TIMER:if(w==17){if(forgeCatalogStyle==6&&owner_.getParamNormalized(forgeMeterId)!=lastMeter_)redraw();for(unsigned i=0;')
    c=replace(c,'std::array<double,capacity> last_{};','std::array<double,capacity> last_{};double lastMeter_=-1.;')
    c=replace(c,'    labels_.draw(dc,L"GENERATED ORIGINAL DSP  /  DEV",12,FW_NORMAL,20,H-61,W-40,19,muted,DT_LEFT);',
        '''    if(forgeCatalogStyle==6){
        const double threshold=-30.+24.*last_[0],ratio=1.+7.*last_[1];
        fill(dc,20,270,W-40,132,RGB(12,20,26));
        labels_.draw(dc,L"TRANSFER  /  6 dB KNEE",11,FW_BOLD,30,273,230,20,white,DT_LEFT);
        const int x0=34,y0=382,x1=253,y1=300;
        for(int j=0;j<=4;++j){const int x=x0+(x1-x0)*j/4,y=y0-(y0-y1)*j/4;line(dc,x,y0,x,y1,RGB(33,46,56));line(dc,x0,y,x1,y,RGB(33,46,56));}
        line(dc,x0,y0,x1,y1,RGB(87,102,113));
        int px=x0,py=y0;
        for(int j=0;j<=192;++j){
            const double in=-48.+j*.25,d=in-threshold;
            const double shaped=d<=-3.?0.:d>=3.?d:(d+3.)*(d+3.)/12.;
            const double out=in-(1.-1./ratio)*shaped;
            const int x=x0+static_cast<int>((x1-x0)*j/192.),y=y0-static_cast<int>((y0-y1)*(out+48.)/48.);
            if(j)line(dc,px,py,x,y,green,2);px=x;py=y;
        }
        lastMeter_=std::clamp(owner_.getParamNormalized(forgeMeterId),0.,1.);
        labels_.draw(dc,L"GAIN REDUCTION",10,FW_BOLD,263,273,145,20,white,DT_LEFT);
        fill(dc,266,300,20,82,RGB(37,48,55));
        const int height=static_cast<int>(82*lastMeter_+.5);
        if(height)fill(dc,266,300,20,height,green);
        wchar_t meter[40]{};std::swprintf(meter,40,L"%.1f dB",30.*lastMeter_);
        labels_.draw(dc,meter,14,FW_BOLD,292,303,110,32,green,DT_LEFT);
        labels_.draw(dc,L"0-30 dB",11,FW_NORMAL,292,340,100,20,muted,DT_LEFT);
    }else labels_.draw(dc,L"GENERATED ORIGINAL DSP  /  DEV",12,FW_NORMAL,20,H-61,W-40,19,muted,DT_LEFT);''')
    (dest/'Controller.cpp').write_text(transform(c),encoding='utf-8')
if __name__=='__main__':emit(Path(sys.argv[1]),Path(sys.argv[2]))
