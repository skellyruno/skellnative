#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <mutex>
#include "InstantContract.h"
#include "ForgeInstant.h"
#include "ForgeSignalCapsule.h"
namespace forge_generated {
Control controls[capacity]{};
unsigned controlCount=0;
std::array<double,capacity> initialTargets{};
}
ForgeModule forgeModules[6]{};
unsigned forgeModuleCount=0;
std::array<unsigned char,32> forgeFingerprint{};
Steinberg::FUID forgeProcessor,forgeController;
std::string forgeName;
namespace forge_layout {int W=0,H=0;}
namespace {
std::array<unsigned char,1352> blob{};
bool signal=false;
std::size_t blobSize=0;
std::once_flag once;
bool loaded=false;
std::uint32_t le(const unsigned char* p)noexcept{return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);}
double dbl(const unsigned char* p)noexcept{std::uint64_t u=0;for(unsigned i=0;i<8;++i)u|=std::uint64_t(p[i])<<(8*i);double v;std::memcpy(&v,&u,8);return v;}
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
    auto* probe=signal?forge_signal_capsule_create(48000.,1,blob.data(),blobSize):forge_instant_create_blob(48000.,1,blob.data(),blobSize);
    if(!probe)return false;
    if(signal)forge_signal_capsule_destroy(probe);else forge_instant_destroy(probe);
    using namespace forge_generated;
    if(signal){
        static constexpr const char* labels[]={"P0","P1","P2","P3"};
        forgeModuleCount=1;forgeModules[0]={L"SIGNAL PROGRAM",0,4};
        for(unsigned i=0;i<4;++i){
            const auto initial=dbl(blob.data()+112+8*i);
            controls[i]={le(blob.data()+96+4*i),labels[i],labels[i],"ratio",0.,1.,initial,initial,false};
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
    forgeName+=signal?" Signal DEV":" Instant DEV";
    forge_layout::W=30+390*forge_layout::columns();
    forge_layout::H=320+200*static_cast<int>((forgeModuleCount+forge_layout::columns()-1)/forge_layout::columns()-1);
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
    return signal?forge_signal_capsule_create(rate,frames,blob.data(),blobSize):forge_instant_create_blob(rate,frames,blob.data(),blobSize);
}
extern "C" void forge_host_destroy(void* p)noexcept{if(signal)forge_signal_capsule_destroy(p);else forge_instant_destroy(p);}
extern "C" unsigned forge_host_latency(void*)noexcept{return 0;}
template<class T> int bridge(void* p,const T*const* in,T*const* out,std::size_t n,const ForgeHybridEvent* events,unsigned k)noexcept{
    if(k>4096||(!events&&k))return 0;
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
