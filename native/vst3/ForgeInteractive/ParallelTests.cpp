// Independent host: load the compiled VST3, not its linked processor source.
#include "GeneratedControls.h"
#include "GeneratedIdentity.h"
#include "InteractiveContract.h"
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
            require(info.name()==FORGE_PLUGIN_NAME,"Unexpected effect identity");
            provider_=owned(new PlugProvider(factory,info));
            require(provider_->initialize(),"Initialize plugin");
        }
        require(provider_!=nullptr,"Missing audio effect");
        component=provider_->getComponentPtr();
        controller=provider_->getControllerPtr();
        audio=FUnknownPtr<IAudioProcessor>(component);
        require(component&&controller&&audio,"Missing processor/controller");
        require(controller->getParameterCount()==static_cast<int32>(controlCount),"Generated parameter count");
        for(int32 i=0;i<static_cast<int32>(controlCount);++i) {
            ParameterInfo p{};require(controller->getParameterInfo(i,p)==kResultOk,"Parameter info");
            require(p.id==controls[i].id && p.defaultNormalizedValue==controls[i].normalizedDefault &&
                    (p.flags&ParameterInfo::kCanAutomate),"Generated parameter ID/default/automation");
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
    void start(double rate,int32 block,int32 format) {
        SpeakerArrangement stereo=SpeakerArr::kStereo;
        require(audio->setBusArrangements(&stereo,1,&stereo,1)==kResultOk,"Stereo arrangement");
        require(component->activateBus(kAudio,kInput,0,true)==kResultOk,"Activate input");
        require(component->activateBus(kAudio,kOutput,0,true)==kResultOk,"Activate output");
        ProcessSetup setup{kOffline,format,block,rate};
        require(audio->setupProcessing(setup)==kResultOk,"Setup processing");
        require(audio->getLatencySamples()==0,"Unexpected added latency");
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
static double physical(unsigned i,double n){
    const auto& p=controls[i];
    return n==p.normalizedDefault?p.initial:p.logarithmic?p.low*std::pow(p.high/p.low,n):p.low+(p.high-p.low)*n;
}
static Codec::Values readPreset(const std::filesystem::path& dir,const char* name){
    Codec::Bytes bytes{};Codec::Values values{};
    std::ifstream stream(dir/(std::string(name)+".forgepreset"),std::ios::binary);
    require(static_cast<bool>(stream.read(reinterpret_cast<char*>(bytes.data()),bytes.size())),"Read exported factory preset");
    require(stream.peek()==std::char_traits<char>::eof()&&Codec::decode(bytes,forgeFingerprint,values),"Validate exact exported preset");
    double trim=-3.,dry=0.,hz=3000.,warm=2.,warmLevel=-6.,bright=1.5,brightLevel=-9.,output=-3.;
    if(std::strcmp(name,"warm-color")==0){warm=3.;warmLevel=0.;brightLevel=-18.;}
    if(std::strcmp(name,"clean-blend")==0){dry=6.;warmLevel=-18.;brightLevel=-18.;}
    const std::pair<const char*,double> expected[]={{"input-trim",trim},{"dry-lane",dry},{"warm-filter",hz},
        {"warm-drive",warm},{"warm-level",warmLevel},{"bright-drive",bright},{"bright-level",brightLevel},{"output-trim",output}};
    for(auto e:expected){const auto i=index(e.first);require(std::abs(physical(i,values[i])-e.second)<1e-9,"Preset physical reference");}
    return values;
}
static void verifyState(Instance& plugin,const Codec::Values& expected){
    MemoryStream stream;Codec::Bytes bytes{};Codec::Values values{};int32 n=0;
    require(plugin.component->getState(&stream)==kResultOk&&stream.seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk,"Get current graph state");
    require(stream.read(bytes.data(),static_cast<int32>(bytes.size()),&n)==kResultOk&&n==static_cast<int32>(bytes.size()),"Read graph state");
    require(Codec::decode(bytes,forgeFingerprint,values)&&values==expected,"Exact normalized state recall");
}
static void verifyEditor(Instance& plugin,const Codec::Values& defaults){
    plugin.preset(defaults);plugin.state();
    auto host=owned(new GestureHost);
    require(plugin.controller->setComponentHandler(host.get())==kResultOk,"Install host gesture endpoint");
    spacer_capture::Surface surface(790,580);
    auto view=owned(plugin.controller->createView(ViewType::kEditor));
    require(view&&view->attached(surface.window,kPlatformTypeHWND)==kResultOk,"Attach generated editor");
    ViewRect size(0,0,790,580);
    require(view->onSize(&size)==kResultOk,"Resize generated editor");
    spacer_capture::pump(30);
    const auto child=GetWindow(surface.window,GW_CHILD);require(child!=nullptr,"Actual editor child");
    for(unsigned slot=0;slot<controlCount;++slot){
        const unsigned i=forgeDisplayOrder[slot];
        const int x=110+190*static_cast<int>(slot%4),y=177+240*static_cast<int>(slot/4);
        const auto before=host->begins;
        SendMessageW(child,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
        SendMessageW(child,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(x,y-28));
        SendMessageW(child,WM_LBUTTONUP,0,MAKELPARAM(x,y-28));
        require(host->begins==before+1&&host->ends==host->begins&&!host->active&&
                host->lastId==controls[i].id&&host->lastValue>defaults[i],"Generated slot drag and ID");
        require(plugin.controller->getParamNormalized(controls[i].id)==host->lastValue,"Controller gesture value");
        require(view->onWheel(-1.f)==kResultOk&&host->begins==before+2&&host->ends==host->begins,"Generated slot wheel");
        SendMessageW(child,WM_LBUTTONDBLCLK,MK_LBUTTON,MAKELPARAM(x,y));
        require(host->begins==before+3&&host->ends==host->begins&&host->lastValue==defaults[i],"Generated slot reset");
    }
    require(view->removed()==kResultOk&&GetWindow(surface.window,GW_CHILD)==nullptr,"Remove generated view");
    require(plugin.controller->setComponentHandler(nullptr)==kResultOk,"Clear host handler");
    std::cout<<"PASS: 24 real editor gestures with generated parameter IDs\n";
}
template<class T> void check(Instance& plugin,double rate,int32 frames,const Codec::Values& preset){
    constexpr bool f32=std::is_same_v<T,float>;
    const auto format=f32?kSample32:kSample64;
    plugin.preset(preset);plugin.start(rate,frames,format);
    const auto count=static_cast<std::size_t>(frames);
    std::array<std::vector<T>,2> in{std::vector<T>(count),std::vector<T>(count)};
    std::array<std::vector<T>,2> out{std::vector<T>(count),std::vector<T>(count)};
    std::array<T*,2> ip{in[0].data(),in[1].data()},op{out[0].data(),out[1].data()};
    AudioBusBuffers ib{},ob{};ib.numChannels=ob.numChannels=2;
    if constexpr(f32){ib.channelBuffers32=ip.data();ob.channelBuffers32=op.data();}
    else{ib.channelBuffers64=ip.data();ob.channelBuffers64=op.data();}
    ProcessData d{};d.processMode=kOffline;d.symbolicSampleSize=format;d.numSamples=frames;
    d.numInputs=d.numOutputs=1;d.inputs=&ib;d.outputs=&ob;
    const auto trim=index("input-trim"),dry=index("dry-lane"),hz=index("warm-filter"),warm=index("warm-drive"),
        wl=index("warm-level"),bright=index("bright-drive"),bl=index("bright-level"),output=index("output-trim");
    auto values=preset;std::array<double,2> z{};
    ParameterChanges changes(static_cast<int32>(controlCount));
    for(int pass=0;pass<6;++pass){
        changes.clearQueue();ib.silenceFlags=pass==5?3:2;
        for(std::size_t i=0;i<count;++i){in[0][i]=T(.4*std::sin(.11*double(std::size_t(pass)*count+i)));in[1][i]=T(.7);}
        if(pass==1)in[0][0]=std::numeric_limits<T>::quiet_NaN();
        if(pass==2){
            int32 q=0;
            auto* a=changes.addParameterData(controls[warm].id,q);
            require(a&&a->addPoint(frames/2,.5,q)==kResultOk,"Warm automation");
            auto* b=changes.addParameterData(controls[output].id,q);
            require(b&&b->addPoint(frames/2,.25,q)==kResultOk,"Output automation");
        }
        if(pass==4){values=preset;plugin.preset(values);}
        d.inputParameterChanges=pass==2?&changes:nullptr;
        require(plugin.audio->process(d)==kResultOk,"Loaded parallel graph audio");
        require((ob.silenceFlags&2)!=0,"Right channel silence");
        for(std::size_t i=0;i<count;++i){
            if(pass==2&&i==count/2){values[warm]=.5;values[output]=.25;}
            const auto gain=[&](unsigned k){return std::pow(10.,physical(k,values[k])/20.);};
            const auto sat=[&](double x,unsigned k){const auto v=physical(k,values[k]);return std::tanh(x*v)/std::tanh(v);};
            const auto coef=-std::expm1(-6.283185307179586*std::min(physical(hz,values[hz]),rate*.49)/rate);
            for(unsigned c=0;c<2;++c){
                const auto raw=(ib.silenceFlags&(uint64{1}<<c))?0.:double(in[c][i]);
                const auto x=(std::isfinite(raw)?raw:0.)*gain(trim);
                z[c]+=coef*(x-z[c]);if(std::abs(z[c])<1e-30)z[c]=0.;
                const auto expected=T((x*gain(dry)+sat(z[c],warm)*gain(wl)+sat(x,bright)*gain(bl))/3.*gain(output));
                require(std::isfinite(out[c][i])&&std::abs(double(out[c][i])-double(expected))<(f32?1e-6:1e-12),"Independent parallel DSP reference");
            }
        }
        verifyState(plugin,values);
    }
    plugin.stop();plugin.state();
}
int main(int argc,char** argv){
    if(argc!=4)return EXIT_FAILURE;
    try{
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        HostApplication context;PluginContextFactory::instance().setPluginContext(&context);
        {
            Instance plugin(argv[1]);
            const std::filesystem::path presets(argv[2]);
            const auto defaults=readPreset(presets,"factory-default");
            for(const auto* name:{"factory-default","warm-color","clean-blend"}){
                const auto values=readPreset(presets,name);
                for(double rate:{1234.568,44100.,48000.,96000.,192000.,1234567.8})
                    for(int32 block:{17,256}){check<float>(plugin,rate,block,values);check<double>(plugin,rate,block,values);}
            }
            verifyEditor(plugin,defaults);
            spacer_capture::captureScales(*plugin.controller,std::filesystem::path(argv[3])/"parallel",790,580);
        }
        PluginContextFactory::instance().setPluginContext(nullptr);
        std::cout<<"PASS: 72 loaded parallel graph audio/preset cases, automation, state and five real editor captures\n";
        return EXIT_SUCCESS;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return EXIT_FAILURE;}
}
