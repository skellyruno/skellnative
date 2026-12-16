// Independent host: load the compiled VST3, not its linked processor source.
#include "GeneratedControls.h"
#include "GeneratedIdentity.h"
#include "InteractiveContract.h"
#include "HybridHostApi.h"
#include "HybridLayout.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "public.sdk/source/common/memorystream.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/plugprovider.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <fstream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <vector>

using namespace Steinberg;
using namespace Steinberg::Vst;
void require(bool ok,const char* what) { if(!ok) throw std::runtime_error(what); }

#include "../tests/SpacerEditorCapture.h"
using namespace forge_generated;
using Codec=forgehost::State<controlCount>;

class Instance {
    VST3::Hosting::Module::Ptr module_;
    IPtr<PlugProvider> provider_;
public:
    IPtr<IComponent> component;
    IPtr<IEditController> controller;
    IPtr<IAudioProcessor> audio;
    explicit Instance(const char* path) {
        std::string error;
        module_=VST3::Hosting::Module::create(path,error);
        if(!module_) throw std::runtime_error(error);
        const auto& factory=module_->getFactory();
        for(const auto& info:factory.classInfos()) {
            if(info.category()!=kVstAudioEffectClass) continue;
            require(!provider_,"Multiple effect classes in fixed pilot");
            const auto* expectedName=std::getenv("FORGE_EXPECTED_PLUGIN_NAME");
            require(info.name()==(expectedName?expectedName:FORGE_PLUGIN_NAME),"Unexpected effect identity");
            provider_=owned(new PlugProvider(factory,info));
            require(provider_->initialize(),"Initialize plugin");
        }
        require(provider_!=nullptr,"Missing audio effect");
        component=provider_->getComponentPtr();
        controller=provider_->getControllerPtr();
        audio=FUnknownPtr<IAudioProcessor>(component);
        require(component&&controller&&audio,"Missing processor/controller");
        const bool pro=std::getenv("FORGE_CATALOG_PRO")!=nullptr;
        require(controller->getParameterCount()==static_cast<int32>(controlCount)+(pro?1:0),"Generated parameter count");
        if(pro){
            ParameterInfo m{};require(controller->getParameterInfo(static_cast<int32>(controlCount),m)==kResultOk,"Meter parameter");
            require(m.id==0x7fff0061u&&(m.flags&ParameterInfo::kIsReadOnly)&&!(m.flags&ParameterInfo::kCanAutomate),"Meter read-only");
        }
        for(int32 i=0;i<static_cast<int32>(controlCount);++i) {
            ParameterInfo p{};require(controller->getParameterInfo(i,p)==kResultOk,"Parameter info");
            require(p.id==controls[i].id && p.defaultNormalizedValue==controls[i].normalizedDefault &&
                    (p.flags&ParameterInfo::kCanAutomate),"Generated parameter ID/default/automation");
            if(std::getenv("FORGE_CATALOG_PHYSICAL")){
                for(double v:{0.,.25,.5,.75,1.}){
                    const auto expected=controls[i].low+(controls[i].high-controls[i].low)*v;
                    const auto actual=controller->normalizedParamToPlain(p.id,v);
                    require(std::abs(actual-expected)<1e-9,"Physical control mapping");
                    require(std::abs(controller->plainParamToNormalized(p.id,actual)-v)<1e-9,"Physical control round trip");
                }
            }
        }
    }
    void state() {
        MemoryStream state;
        require(component->getState(&state)==kResultOk,"Get state");
        require(state.getSize()==static_cast<int64>(Codec::Bytes{}.size()),"Missing graph state");
        require(state.seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk,"Rewind state");
        require(component->setState(&state)==kResultOk,"Restore state");
        require(state.seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk,"Rewind controller state");
        require(controller->setComponentState(&state)==kResultOk,"Restore controller");
        MemoryStream foreign;
        char invalid[]="different graph";
        require(foreign.write(invalid,static_cast<int32>(sizeof(invalid)),nullptr)==kResultOk,"Write foreign state");
        require(foreign.seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk,"Rewind foreign state");
        require(component->setState(&foreign)!=kResultOk,"Accepted foreign graph state");
    }
    void preset(const Codec::Values& values) {
        MemoryStream stream;auto bytes=Codec::encode(values,forgeFingerprint);
        require(stream.write(bytes.data(),static_cast<int32>(bytes.size()),nullptr)==kResultOk,"Write preset");
        require(stream.seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk,"Rewind preset");
        require(component->setState(&stream)==kResultOk,"Restore active preset");
    }
    void start(double rate,int32 block,int32 format,int32 mode=kOffline) {
        SpeakerArrangement stereo=SpeakerArr::kStereo;
        require(audio->setBusArrangements(&stereo,1,&stereo,1)==kResultOk,"Stereo arrangement");
        require(component->activateBus(kAudio,kInput,0,true)==kResultOk,"Activate input");
        require(component->activateBus(kAudio,kOutput,0,true)==kResultOk,"Activate output");
        ProcessSetup setup{mode,format,block,rate};
        require(audio->setupProcessing(setup)==kResultOk,"Setup processing");
#ifdef FORGE_GENERIC_LAYOUT
        require(audio->getLatencySamples()==0,"Original live chain should have zero declared latency");
#else
        require(audio->getLatencySamples()>0,"Missing pitch backend latency");
#endif
        require(component->setActive(true)==kResultOk,"Set active");
        require(audio->setProcessing(true)==kResultOk,"Start processing");
    }
    void stop() {
        require(audio->setProcessing(false)==kResultOk,"Stop processing");
        require(component->setActive(false)==kResultOk,"Deactivate");
    }
};

// Real IComponentHandler endpoint for the HWND test. The controller must
// transmit actual begin/perform/end messages; no direct DSP calls from UI.
class GestureHost final : public IComponentHandler {
public:
    tresult PLUGIN_API queryInterface(const TUID iid,void** obj) override {
        if(!obj)return kInvalidArgument;
        *obj=nullptr;
        if(FUnknownPrivate::iidEqual(iid,FUnknown::iid)||
           FUnknownPrivate::iidEqual(iid,IComponentHandler::iid)) {
            *obj=static_cast<IComponentHandler*>(this);addRef();return kResultOk;
        }
        return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override{return ++refs_;}
    uint32 PLUGIN_API release() override{
        const auto remaining=--refs_;if(!remaining)delete this;return remaining;
    }
    tresult PLUGIN_API beginEdit(ParamID id) override{
        if(active)return kResultFalse;active=true;lastId=id;++begins;return kResultOk;
    }
    tresult PLUGIN_API performEdit(ParamID id,ParamValue value) override{
        if(!active||id!=lastId||!forgehost::valid(value))return kResultFalse;
        lastValue=value;++edits;return kResultOk;
    }
    tresult PLUGIN_API endEdit(ParamID id) override{
        if(!active||id!=lastId)return kResultFalse;active=false;++ends;return kResultOk;
    }
    tresult PLUGIN_API restartComponent(int32) override{return kResultOk;}
    ParamID lastId=0;double lastValue=0;
    unsigned begins=0,edits=0,ends=0;bool active=false;
private:std::atomic<uint32> refs_{1};
};

static unsigned index(const char* key){
    for(unsigned i=0;i<controlCount;++i)if(std::strcmp(key,controls[i].key)==0)return i;
    throw std::runtime_error("Missing control key");
}
static Codec::Values preset(const std::filesystem::path& dir,const char* name){
    Codec::Bytes bytes{};Codec::Values v{};
    std::ifstream in(dir/(std::string(name)+".forgepreset"),std::ios::binary);
    require(static_cast<bool>(in.read(reinterpret_cast<char*>(bytes.data()),bytes.size())),"Read exported state");
    require(in.peek()==std::char_traits<char>::eof()&&Codec::decode(bytes,forgeFingerprint,v),"Valid generated preset");
    return v;
}
static void verifyState(Instance& plugin,const Codec::Values& expected){
    MemoryStream stream;Codec::Bytes bytes{};Codec::Values v{};int32 n=0;
    require(plugin.component->getState(&stream)==kResultOk&&stream.seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk,"Get current state");
    require(stream.read(bytes.data(),static_cast<int32>(bytes.size()),&n)==kResultOk&&n==static_cast<int32>(bytes.size()),"Read state");
    require(Codec::decode(bytes,forgeFingerprint,v)&&v==expected,"Exact normalized state");
}
static void verifyEditor(Instance& plugin,const Codec::Values& defaults){
    plugin.preset(defaults);plugin.state();auto host=owned(new GestureHost);
    require(plugin.controller->setComponentHandler(host.get())==kResultOk,"Host handler");
    const bool custom=std::getenv("FORGE_CUSTOM_LAYOUT")!=nullptr;
    const int expectedWidth=custom?760:forge_layout::W;
    const int expectedHeight=custom?std::max(440,120+160*static_cast<int>((controlCount+3)/4)):std::getenv("FORGE_CATALOG_PRO")?470:forge_layout::H;
    auto view=owned(plugin.controller->createView(ViewType::kEditor));
    require(bool(view),"Create vocal editor");
    ViewRect nativeSize{};require(view->getSize(&nativeSize)==kResultOk&&
        nativeSize.getWidth()==expectedWidth&&nativeSize.getHeight()==expectedHeight,"Actual editor logical geometry");
    spacer_capture::Surface surface(expectedWidth,expectedHeight);
    require(view->attached(surface.window,kPlatformTypeHWND)==kResultOk,"Attach vocal editor");
    ViewRect size(0,0,expectedWidth,expectedHeight);require(view->onSize(&size)==kResultOk,"Resize vocal editor");
    spacer_capture::pump(30);auto child=GetWindow(surface.window,GW_CHILD);require(child!=nullptr,"Actual HWND");
    for(unsigned i=0;i<controlCount;++i){
        const int slot=static_cast<int>(controlCount)-1-static_cast<int>(i);
        const int x=custom?104+176*(slot%4):forge_layout::center(i);
        const int y=custom?128+160*(slot/4):173+forge_layout::rowY(i);
        const int delta=defaults[i]>.8?28:-28;const auto before=host->begins;
        SendMessageW(child,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
        SendMessageW(child,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(x,y+delta));
        SendMessageW(child,WM_LBUTTONUP,0,MAKELPARAM(x,y+delta));
        require(host->begins==before+1&&host->ends==host->begins&&!host->active&&
                host->lastId==controls[i].id&&host->lastValue!=defaults[i],"Actual generated drag");
        require(view->onWheel(-1.f)==kResultOk&&host->begins==before+2&&host->ends==host->begins,"Actual wheel");
        SendMessageW(child,WM_LBUTTONDBLCLK,MK_LBUTTON,MAKELPARAM(x,y));
        require(host->begins==before+3&&host->ends==host->begins&&host->lastValue==defaults[i],"Actual reset");
    }
    if(custom){
        const auto before=host->begins;
        SendMessageW(child,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(50,20));
        SendMessageW(child,WM_LBUTTONUP,0,MAKELPARAM(50,20));
        require(host->begins==before,"Label must not begin a gesture");
        SendMessageW(child,WM_KEYDOWN,VK_RIGHT,0);
        require(view->onWheel(defaults[0]>.8?-1.f:1.f)==kResultOk&&host->lastId==controls[0].id&&
            host->begins==before+1&&host->ends==host->begins,"Custom layout focus navigation");
        plugin.preset(defaults);plugin.state();
        std::cout<<"PASS: actual custom layout dimensions, reversed parameter positions, label and keyboard focus\n";
    }
    require(view->removed()==kResultOk&&GetWindow(surface.window,GW_CHILD)==nullptr,"Remove view");
    require(plugin.controller->setComponentHandler(nullptr)==kResultOk,"Clear handler");
    std::cout<<"PASS: "<<3*controlCount<<" real HWND gestures\n";
}
template<class T> void check(Instance& plugin,double rate,int32 block,const Codec::Values& initial){
    constexpr bool f32=std::is_same_v<T,float>;
    plugin.preset(initial);plugin.start(rate,block,f32?kSample32:kSample64);
    auto destroy=[](void* p){forge_host_destroy(p);};
    std::unique_ptr<void,decltype(destroy)> ref(forge_host_create(rate,block),destroy);require(bool(ref),"Prepare reference");
    const auto latency=forge_host_latency(ref.get());require(plugin.audio->getLatencySamples()==latency,"Exact backend latency");
    std::vector<T> l(block),r(block),a(block),b(block),aa(block),bb(block);
    T* ip[]{l.data(),r.data()};T* op[]{a.data(),b.data()};const T* ri[]{l.data(),r.data()};T* ro[]{aa.data(),bb.data()};
    AudioBusBuffers ib{},ob{};ib.numChannels=ob.numChannels=2;
    if constexpr(f32){ib.channelBuffers32=ip;ob.channelBuffers32=op;}else{ib.channelBuffers64=ip;ob.channelBuffers64=op;}
    ProcessData d{};d.processMode=kOffline;d.symbolicSampleSize=f32?kSample32:kSample64;d.numSamples=block;
    d.numInputs=d.numOutputs=1;d.inputs=&ib;d.outputs=&ob;
    auto reference=[&](std::size_t n,const ForgeHybridEvent* events,unsigned count){
        if constexpr(std::is_same_v<T,float>)return forge_host_process32(ref.get(),ri,ro,n,events,count);
        else return forge_host_process64(ref.get(),ri,ro,n,events,count);
    };
    std::array<ForgeHybridEvent,controlCount> restore{};
    auto values=initial;
    for(unsigned i=0;i<controlCount;++i)restore[i]={0,controls[i].id,values[i]};
    require(reference(0,restore.data(),static_cast<unsigned>(restore.size()))==1,"Reference preset");
    ParameterChanges changes(static_cast<int32>(controlCount));
#if !defined(FORGE_LIVE_LAYOUT) && !defined(FORGE_GENERIC_LAYOUT)
    const unsigned mix=index("echo--mix");
#endif
    double energy=0.,tail=0.;const int passes=std::max(12,static_cast<int>(rate*.3/block));
    for(int pass=0;pass<passes;++pass){
        changes.clearQueue();d.inputParameterChanges=nullptr;ib.silenceFlags=0;
        for(int i=0;i<block;++i){const auto x=pass<passes/2?.18*std::sin(6.283185307179586*217.*(double(pass)*block+i)/rate):0.;
            l[i]=T(x);r[i]=T(x*.65);}
        if(pass==1)l[0]=std::numeric_limits<T>::quiet_NaN();
        std::array<ForgeHybridEvent,controlCount> events{};unsigned n=0;
        if(pass==2){
#if defined(FORGE_LIVE_LAYOUT) || defined(FORGE_GENERIC_LAYOUT)
            for(unsigned i=0;i<controlCount;++i){
                const auto v=values[i]>.5?.2:.8;
                events[n++]={static_cast<std::uint32_t>(block/2),controls[i].id,v};values[i]=v;
            }
#else
            events[n++]={static_cast<std::uint32_t>(block/2),controls[mix].id,.65};values[mix]=.65;
#endif
            for(unsigned i=0;i<n;++i){
                int32 q=0;auto* queue=changes.addParameterData(events[i].id,q);
                require(queue&&queue->addPoint(static_cast<int32>(events[i].offset),events[i].value,q)==kResultOk,"Host queue");
            }
            d.inputParameterChanges=&changes;
        }
        if(pass==4){values=initial;plugin.preset(values);
            require(reference(0,restore.data(),static_cast<unsigned>(restore.size()))==1,"Reference active restore");}
        require(plugin.audio->process(d)==kResultOk,"Loaded vocal processor");
        require(reference(block,events.data(),n)==1,"Separate linked runtime reference");
        for(int i=0;i<block;++i){
            require(std::isfinite(a[i])&&std::isfinite(b[i])&&std::abs(double(a[i])-double(aa[i]))<(f32?2e-6:1e-10)&&
                    std::abs(double(b[i])-double(bb[i]))<(f32?2e-6:1e-10),"Loaded binary / generated runtime parity");
            energy+=double(a[i])*a[i];if(pass>=passes/2)tail+=double(a[i])*a[i];
        }
        if(pass==2||pass==4)verifyState(plugin,values);
    }
#ifdef FORGE_GENERIC_LAYOUT
    require(energy>1e-8&&std::isfinite(tail),"Nonzero signal and finite decay");
#else
    require(energy>1e-8&&tail>1e-10,"Nonzero signal and delayed tail");
#endif
    plugin.stop();plugin.state();
}
#include "CatalogEvidence.h"
int main(int argc,char** argv){
    if(argc!=4)return EXIT_FAILURE;
    try{
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        HostApplication context;PluginContextFactory::instance().setPluginContext(&context);
        {
            if(std::getenv("FORGE_REJECT_LAYOUT")){
                std::string error;
                auto module=VST3::Hosting::Module::create(argv[1],error);
                if(module)for(const auto& info:module->getFactory().classInfos())
                    require(info.category()!=kVstAudioEffectClass,"Malformed layout registered an effect");
                module.reset();
                PluginContextFactory::instance().setPluginContext(nullptr);
                std::cout<<"PASS: malformed layout refused effect registration\n";return EXIT_SUCCESS;
            }
            Instance plugin(argv[1]);const std::filesystem::path presets(argv[2]);
            std::vector<std::string> names{"factory-default","dry-vocal","wide-vocal"};
            if(std::getenv("FORGE_CATALOG_PHYSICAL")){
                for(const auto& entry:std::filesystem::directory_iterator(presets)){
                    const auto stem=entry.path().stem().string();
                    if(entry.is_regular_file()&&entry.path().extension()==".forgepreset"&&stem.rfind("catalog-",0)==0)names.push_back(stem);
                }
                require(names.size()==6,"Missing named catalog presets");
                std::sort(names.begin()+3,names.end());
            }
            for(const auto& name:names){
                auto values=preset(presets,name.c_str());
                for(double rate:{44100.,48000.,96000.,192000.})
                    for(int32 block:{64,256}){check<float>(plugin,rate,block,values);check<double>(plugin,rate,block,values);}
            }
            // Do not claim support for unsupported SDK stress sample rates.
            for(double rate:{1234.568,1234567.8}){
                ProcessSetup setup{kOffline,kSample64,64,rate};
                require(plugin.audio->setupProcessing(setup)!=kResultOk,"Reject unsupported rate");
            }
            const auto defaults=preset(presets,"factory-default");
            verifyEditor(plugin,defaults);
            if(std::getenv("FORGE_CATALOG_EVIDENCE")){
                const auto evidence=std::filesystem::path(argv[3])/"evidence";
                catalogEvidence(plugin,defaults,evidence);
                catalogPaced(argv[1],defaults,evidence);
            }
            if(std::getenv("FORGE_CATALOG_PRO"))catalogMeter(argv[1],plugin,defaults);
            const bool custom=std::getenv("FORGE_CUSTOM_LAYOUT")!=nullptr;
            spacer_capture::captureScales(*plugin.controller,std::filesystem::path(argv[3])/"vocal",custom?760:forge_layout::W,custom?std::max(440,120+160*static_cast<int>((controlCount+3)/4)):std::getenv("FORGE_CATALOG_PRO")?470:forge_layout::H);
        }
        PluginContextFactory::instance().setPluginContext(nullptr);
        std::cout<<"PASS: "<<(std::getenv("FORGE_CATALOG_PHYSICAL")?96:48)<<" loaded vocal-suite cases, backend latency, automation, state and real captures\n";return EXIT_SUCCESS;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return EXIT_FAILURE;}
}
