#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <mutex>
#include "InstantContract.h"
#include "VisualLayoutResource.h"
#include "ForgeInstant.h"
#include "ForgeSignalCapsule.h"
#include "ForgeUnifiedProduct.h"
namespace forge_generated {
Control controls[capacity]{};
unsigned controlCount=0;
std::array<double,capacity> initialTargets{};
}
forge_visual::Layout forgeVisual{};
ForgeModule forgeModules[6]{};
unsigned forgeModuleCount=0;
bool forgeUnified=false;
unsigned forgeCatalogStyle=0;
std::array<unsigned char,32> forgeFingerprint{};
Steinberg::FUID forgeProcessor,forgeController;
std::string forgeName;
namespace forge_layout {int W=0,H=0;}
namespace {
std::array<unsigned char,20100> blob{};
bool signal=false;
std::size_t blobSize=0;
std::once_flag once;
bool loaded=false;
std::uint32_t le(const unsigned char* p)noexcept{return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);}
double dbl(const unsigned char* p)noexcept{std::uint64_t u=0;for(unsigned i=0;i<8;++i)u|=std::uint64_t(p[i])<<(8*i);double v;std::memcpy(&v,&u,8);return v;}
std::uint32_t crc32(const unsigned char* p,std::size_t n)noexcept{
    std::uint32_t c=0xffffffffu;for(std::size_t i=0;i<n;++i){c^=p[i];for(unsigned k=0;k<8;++k)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));}return c^0xffffffffu;
}
struct Field{const char* title;const char* unit;double low,high;bool log;};
constexpr Field fields[3][4]={
    {{"EQ Frequency","Hz",20.,20000.,true},{"EQ Gain","dB",-18.,18.,false},{"EQ Q","x",.25,8.,false}},
    {{"Comp Threshold","dB",-60.,-3.,false},{"Comp Ratio","x",1.,20.,false},{"Comp Attack","ms",1.,100.,false},{"Comp Release","ms",20.,1000.,false}},
    {{"Color Drive","x",.1,8.,false}}
};
constexpr const wchar_t* titles[]={L"PARAMETRIC EQ",L"COMPRESSOR",L"SATURATION"};
bool load(){
    HMODULE module=nullptr;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&blob),&module))return false;
    wchar_t path[32768]{};auto n=GetModuleFileNameW(module,path,32768);if(!n||n>=32768)return false;
    const auto resource=std::filesystem::path(path).parent_path().parent_path()/"Resources"/"instant.skellgraph";
    std::ifstream in(resource,std::ios::binary);if(!in)return false;
    in.read(reinterpret_cast<char*>(blob.data()),blob.size());blobSize=static_cast<std::size_t>(in.gcount());
    if(in.bad()||in.peek()!=std::char_traits<char>::eof())return false;
    // Validate the whole untrusted pack with the same native parser used for
    // graph creation. Never register a class from an invalid resource.
    signal=blobSize>=8&&std::memcmp(blob.data(),"SKFGSG01",8)==0;
    forgeUnified=blobSize>=8&&std::memcmp(blob.data(),"SKFGUP01",8)==0;
    if(forgeUnified){
        if(blobSize<224||le(blob.data()+8)!=blobSize||crc32(blob.data(),blobSize-4)!=le(blob.data()+blobSize-4)||
           le(blob.data()+12)<1||le(blob.data()+12)>4||
           std::memcmp(blob.data()+64,blob.data()+112,32)!=0||
           !std::any_of(blob.begin()+16,blob.begin()+32,[](auto v){return v!=0;})||
           !std::any_of(blob.begin()+32,blob.begin()+48,[](auto v){return v!=0;})||
           !std::any_of(blob.begin()+48,blob.begin()+64,[](auto v){return v!=0;})||
           std::memcmp(blob.data()+32,blob.data()+48,16)==0)return false;
    }
    auto* probe=forgeUnified?forge_product_create(48000.,1,blob.data()+96,blobSize-100):
        signal?forge_signal_capsule_create(48000.,1,blob.data(),blobSize):forge_instant_create_blob(48000.,1,blob.data(),blobSize);
    if(!probe)return false;
    if(forgeUnified)forge_product_destroy(probe);else if(signal)forge_signal_capsule_destroy(probe);else forge_instant_destroy(probe);
    using namespace forge_generated;
    if(forgeUnified){
        static constexpr const char* labels[]={"P0","P1","P2","P3","Mix"};
        const auto* payload=blob.data()+96;
        forgeModuleCount=le(blob.data()+12);
        if(le(payload+12)!=5*forgeModuleCount)return false;
        const auto* graph=payload+48+12*5*forgeModuleCount;
        const auto* stage=graph+12;
        for(unsigned g=0;g<forgeModuleCount;++g){
            forgeModules[g]={le(stage)==2?L"SPECTRAL PROGRAM":L"SIGNAL PROGRAM",controlCount,5};
            for(unsigned i=0;i<5;++i){
                const auto* entry=payload+48+12*controlCount;
                const auto initial=dbl(stage+8+8*i);
                controls[controlCount]={le(entry),labels[i],labels[i],"ratio",0.,1.,initial,initial,false};
                initialTargets[controlCount++]=dbl(entry+4);
            }
            stage+=48+le(stage+4);
        }
    }else if(signal){
        static constexpr const char* labels[]={"P0","P1","P2","P3"};
        static constexpr const char* ember[]={"Drive","Tone","Blend","Level"};
        static constexpr const char* strike[]={"Punch","Attack","Body","Amount"};
        static constexpr const char* ghost[]={"Time","Blend","Tone","Level"};
        static constexpr unsigned char emberId[]={0x9a,0x6d,0x71,0xc2,0x4b,0x8e,0x4a,0x31,0x91,0xd8,0x9a,0x7f,0x30,0xb2,0xe2,0x01};
        static constexpr unsigned char strikeId[]={0xda,0x73,0xe2,0x04,0x1b,0x9f,0x4e,0x42,0x8b,0x01,0xd3,0x91,0x7c,0xbe,0x52,0x02};
        static constexpr unsigned char ghostId[]={0xce,0x81,0xb3,0xa7,0x62,0xd9,0x4d,0x73,0x95,0x22,0xac,0x9e,0x4f,0x6b,0x83,0x03};
        static constexpr const char* veil[]={"Frequency","Q","Gain","Mix"};
        static constexpr unsigned char veilId[]={0xb6,0xc4,0xc8,0x8e,0xd1,0x33,0x47,0xf8,0x99,0x5b,0x27,0x09,0xc4,0x2e,0x55,0x04};
        static constexpr const char* grasp[]={"Threshold","Depth","Attack","Release"};
        static constexpr unsigned char graspId[]={0xd1,0xac,0x67,0xb4,0x8e,0x25,0x4e,0x96,0xa9,0xf2,0x79,0xf3,0x6d,0x6b,0x65,0x05};
        static constexpr const char* pro[]={"Threshold","Ratio","Attack","Release"};
        static constexpr unsigned char proId[]={0x2d,0x70,0xec,0x50,0x73,0xdf,0x49,0x4e,0xbc,0x82,0xa6,0x7c,0xab,0xf0,0x62,0x07};
        const char* const* names=labels;
        const wchar_t* title=L"SIGNAL PROGRAM";
        if(std::memcmp(blob.data()+16,emberId,16)==0){names=ember;title=L"EMBER SATURATION";forgeCatalogStyle=1;}
        else if(std::memcmp(blob.data()+16,strikeId,16)==0){names=strike;title=L"STRIKE TRANSIENT";forgeCatalogStyle=2;}
        else if(std::memcmp(blob.data()+16,ghostId,16)==0){names=ghost;title=L"GHOST SHORT ECHO";forgeCatalogStyle=3;}
        else if(std::memcmp(blob.data()+16,veilId,16)==0){names=veil;title=L"VEIL PARAMETRIC EQ";forgeCatalogStyle=4;}
        else if(std::memcmp(blob.data()+16,graspId,16)==0){names=grasp;title=L"GRASP COMPRESSION";forgeCatalogStyle=5;}
        else if(std::memcmp(blob.data()+16,proId,16)==0){names=pro;title=L"STEREO SOFT KNEE";forgeCatalogStyle=6;}
        forgeModuleCount=1;forgeModules[0]={title,0,4};
        for(unsigned i=0;i<4;++i){
            const auto initial=dbl(blob.data()+112+8*i);
            // Display ranges only: normalized host state and DSP are unchanged.
            struct Display {const char* unit;double low,high;};
            static constexpr Display ranges[7][4]={
                {{"ratio",0.,1.},{"ratio",0.,1.},{"ratio",0.,1.},{"ratio",0.,1.}},
                {{"x",1.,5.},{"ms",.08,.88},{"%",0.,100.},{"x",.5,1.5}},
                {{"%",-100.,100.},{"ms",1.,10.},{"ms",20.,200.},{"%",0.,100.}},
                {{"ms",15.,200.},{"%",0.,100.},{"ms",.1,1.1},{"x",.5,1.5}},
                {{"Hz",100.,8000.},{"x",.5,4.},{"dB",-12.,12.},{"%",0.,100.}},
                {{"dB",-30.,-6.},{"%",0.,100.},{"ms",1.,30.},{"ms",30.,300.}},
                {{"dB",-30.,-6.},{"x",1.,8.},{"ms",1.,30.},{"ms",30.,300.}}
            };
            const auto& v=ranges[forgeCatalogStyle][i];
            controls[i]={le(blob.data()+96+4*i),names[i],names[i],v.unit,v.low,v.high,
                         v.low+(v.high-v.low)*initial,initial,false};
            initialTargets[i]=dbl(blob.data()+144+8*i);
        }
        controlCount=4;
    }else{
    forgeModuleCount=le(blob.data()+12);
    for(unsigned g=0;g<forgeModuleCount;++g){
        const auto* p=blob.data()+96+120*g;
        const auto kind=le(p),count=le(p+4);
        forgeModules[g]={titles[kind],controlCount,count};
        for(unsigned i=0;i<count;++i){
            const auto& f=fields[kind][i];auto& c=controls[controlCount];
            c={le(p+8+4*i),f.title,f.title,f.unit,f.low,f.high,dbl(p+24+8*i),dbl(p+56+8*i),f.log};
            initialTargets[controlCount++]=dbl(p+88+8*i);
        }
    }
    }
    // Canonical text is the portable graph format's CID representation.
    // Use SDK conversion instead of duplicating platform GUID byte order.
    constexpr char digits[]="0123456789ABCDEF";
    auto uid=[&](unsigned offset,Steinberg::FUID& id){
        char hex[33]{};
        for(unsigned i=0;i<16;++i){const auto v=blob[offset+i];hex[2*i]=digits[v>>4];hex[2*i+1]=digits[v&15];}
        return id.fromString(hex);
    };
    if(!uid(32,forgeProcessor)||!uid(48,forgeController))return false;
    std::copy_n(blob.data()+64,32,forgeFingerprint.begin());
    constexpr char hex[]="0123456789ABCDEF";
    forgeName="Skell Forge ";
    for(unsigned i=0;i<6;++i){const auto v=blob[16+i];forgeName+=hex[v>>4];forgeName+=hex[v&15];}
    forgeName+=forgeUnified?" Unified DEV":signal?" Signal DEV":" Instant DEV";
    forge_layout::W=30+(forge_layout::panelWidthAt(0)+10)*forge_layout::columns();
    forge_layout::H=320+200*static_cast<int>((forgeModuleCount+forge_layout::columns()-1)/forge_layout::columns()-1);
    if(forgeCatalogStyle==6){
#ifndef FORGE_SIGNAL_STATE_METER
        return false;
#endif
        for(unsigned i=0;i<controlCount;++i)if(controls[i].id==forgeMeterId)return false;
        forge_layout::H=470;
    }
    // Optional UI resource: absent retains legacy UI; invalid fails closed.
    std::array<std::uint32_t,capacity> ids{};
    for(unsigned i=0;i<controlCount;++i)ids[i]=controls[i].id;
    const auto visualStatus=forge_visual::readResource(resource.parent_path()/"visual.skellui",
        forgeFingerprint.data(),blob.data()+16,ids.data(),controlCount,forgeVisual);
    if(visualStatus==forge_visual::ResourceStatus::invalid)return false;
    if(visualStatus==forge_visual::ResourceStatus::loaded){
        // The custom layout ABI cannot represent the protected Grasp Pro
        // meter. Only qualified direct Signal versions may replace an editor.
        if(signal&&(forgeCatalogStyle==6||blobSize<188||
           (std::memcmp(blob.data()+176,"SKSIG002",8)!=0&&
            std::memcmp(blob.data()+176,"SKSIG003",8)!=0&&
            std::memcmp(blob.data()+176,"SKSIG004",8)!=0)))return false;
        forge_layout::W=forgeVisual.width;forge_layout::H=forgeVisual.height;
    }
    return true;
}
}
bool loadForgeContract() noexcept{
    try{std::call_once(once,[]{try{loaded=load();}catch(...){loaded=false;}});return loaded;}catch(...){return false;}
}
// This bridge preserves the existing Processor.cpp's host ABI. The only
// source of executable DSP is the statically linked, precompiled engine.
#include "HybridHostApi.h"
extern "C" void* forge_host_create(double rate,std::size_t frames)noexcept{
    if(!loaded)return nullptr;
    if(forgeUnified)return frames<=8192?forge_product_create(rate,static_cast<unsigned>(frames),blob.data()+96,blobSize-100):nullptr;
    return signal?forge_signal_capsule_create(rate,frames,blob.data(),blobSize):forge_instant_create_blob(rate,frames,blob.data(),blobSize);
}
extern "C" void forge_host_destroy(void* p)noexcept{if(forgeUnified)forge_product_destroy(p);else if(signal)forge_signal_capsule_destroy(p);else forge_instant_destroy(p);}
extern "C" unsigned forge_host_latency(void* p)noexcept{return forgeUnified?forge_product_latency(p):0;}
template<class T> int bridge(void* p,const T*const* in,T*const* out,std::size_t n,const ForgeHybridEvent* events,unsigned k)noexcept{
    if(k>4096||(!events&&k))return 0;
    if(forgeUnified){
        std::array<ForgeProductEvent,4096> s;
        for(unsigned i=0;i<k;++i)s[i]={events[i].offset,events[i].id,events[i].value};
        if constexpr(std::is_same_v<T,float>)return forge_product_process32(p,in,out,n,s.data(),k);
        else return forge_product_process64(p,in,out,n,s.data(),k);
    }
    if(signal){
        std::array<ForgeSignalEvent,4096> s;
        for(unsigned i=0;i<k;++i)s[i]={events[i].offset,events[i].id,events[i].value};
        if constexpr(std::is_same_v<T,float>)return forge_signal_capsule_process32(p,in,out,n,s.data(),k);
        else return forge_signal_capsule_process64(p,in,out,n,s.data(),k);
    }
    std::array<ForgeInstantEvent,4096> e;
    for(unsigned i=0;i<k;++i)e[i]={events[i].offset,events[i].id,events[i].value};
    if constexpr(std::is_same_v<T,float>)return forge_instant_process32(p,in,out,n,e.data(),k);
    else return forge_instant_process64(p,in,out,n,e.data(),k);
}
extern "C" int forge_host_process32(void* p,const float*const* in,float*const* out,std::size_t n,const ForgeHybridEvent* e,unsigned k)noexcept{return bridge(p,in,out,n,e,k);}
extern "C" int forge_host_process64(void* p,const double*const* in,double*const* out,std::size_t n,const ForgeHybridEvent* e,unsigned k)noexcept{return bridge(p,in,out,n,e,k);}

// Serialized audio-owner query; VST3 host routes output parameters to the
// corresponding controller. Never share processor state via a DLL global.
double forge_meter_value(void* p)noexcept{
    if(forgeCatalogStyle!=6||!p||!signal)return 0.;
#ifdef FORGE_SIGNAL_STATE_METER
    double gr=0.;
    if(!forge_signal_capsule_read_state(p,0,1,&gr)||!std::isfinite(gr))return 0.;
    return std::clamp(-20.*std::log10(std::max(1e-12,1.-gr))/30.,0.,1.);
#else
    return 0.;
#endif
}
