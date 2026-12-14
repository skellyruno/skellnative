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
            require(info.name()=="Skell Forge Interactive DEV","Unexpected effect identity");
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

static void verifyEditor(Instance& plugin) {
    Codec::Values values{};
    for(std::size_t i=0;i<controlCount;++i)values[i]=controls[i].normalizedDefault;
    plugin.preset(values);plugin.state();
    auto host=owned(new GestureHost);
    require(plugin.controller->setComponentHandler(host.get())==kResultOk,"Install real component handler");
    spacer_capture::Surface surface(600,340);
    auto view=owned(plugin.controller->createView(ViewType::kEditor));
    require(view!=nullptr&&view->attached(surface.window,kPlatformTypeHWND)==kResultOk,"Attach interactive view");
    ViewRect size(0,0,600,340);
    require(view->onSize(&size)==kResultOk,"Resize interactive view");
    spacer_capture::pump(30);
    auto child=GetWindow(surface.window,GW_CHILD);require(child!=nullptr,"Actual editor child");
    double gainGesture=0;
    for(unsigned i=0;i<controlCount;++i) {
        const int x=110+190*static_cast<int>(i),y=177;
        const auto before=host->begins;
        SendMessageW(child,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
        SendMessageW(child,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(x,y-28));
        SendMessageW(child,WM_LBUTTONUP,0,MAKELPARAM(x,y-28));
        require(host->begins==before+1&&host->ends==host->begins&&!host->active&&
                host->lastId==controls[i].id&&host->lastValue>values[i],"Real HWND drag gesture");
        require(plugin.controller->getParamNormalized(controls[i].id)==host->lastValue,"Controller drag value");
        if(i==0)gainGesture=host->lastValue;
        require(view->onWheel(-1.f)==kResultOk&&host->begins==before+2&&host->ends==host->begins,
                "Real view wheel gesture");
        SendMessageW(child,WM_LBUTTONDBLCLK,MK_LBUTTON,MAKELPARAM(x,y));
        require(host->begins==before+3&&host->ends==host->begins&&host->lastValue==values[i],"Real HWND reset gesture");
    }
    require(view->removed()==kResultOk&&GetWindow(surface.window,GW_CHILD)==nullptr,"Remove interactive view");
    require(plugin.controller->setComponentHandler(nullptr)==kResultOk,"Clear host handler");
    // Emulate the host forwarding the gain gesture to the loaded processor.
    plugin.start(48000.,64,kSample64);
    std::array<double,64> l{},r{},ol{},orr{};l.fill(.2);
    double* ip[]{l.data(),r.data()};double* op[]{ol.data(),orr.data()};
    AudioBusBuffers in{},out{};in.numChannels=out.numChannels=2;
    in.channelBuffers64=ip;out.channelBuffers64=op;in.silenceFlags=2;
    ParameterChanges changes(1);int32 idx=0;
    auto* queue=changes.addParameterData(controls[0].id,idx);
    require(queue&&queue->addPoint(0,gainGesture,idx)==kResultOk,"Forward editor gesture");
    ProcessData d{};d.processMode=kOffline;d.symbolicSampleSize=kSample64;d.numSamples=64;
    d.numInputs=d.numOutputs=1;d.inputs=&in;d.outputs=&out;d.inputParameterChanges=&changes;
    require(plugin.audio->process(d)==kResultOk,"Process forwarded gesture");
    const double gain=std::pow(10.,(-60.+84.*gainGesture)/20.);
    const double coef=-std::expm1(-6.283185307179586*3500./48000.);
    double z=0.;
    for(unsigned i=0;i<64;++i){
        z+=coef*(.2*gain-z);
        const auto expected=std::tanh(z*1.7)/std::tanh(1.7);
        require(std::abs(ol[i]-expected)<1e-12&&orr[i]==0.,"Editor-to-host-to-DSP parity");
    }
    plugin.stop();
    plugin.preset(values);plugin.state();
    std::cout<<"PASS: 9 real editor drag/wheel/reset gestures and host-queued audio parity\n";
}

template<class T> void check(Instance& plugin,double rate,int32 frames) {
    constexpr bool f32=std::is_same_v<T,float>;
    const auto format=f32?kSample32:kSample64;
    Codec::Values values{};for(std::size_t i=0;i<controlCount;++i)values[i]=controls[i].normalizedDefault;
    plugin.preset(values);plugin.start(rate,frames,format);
    const auto count=static_cast<std::size_t>(frames);
    std::array<std::vector<T>,2> in{std::vector<T>(count),std::vector<T>(count)};
    std::array<std::vector<T>,2> out{std::vector<T>(count),std::vector<T>(count)};
    std::array<T*,2> ip{in[0].data(),in[1].data()},op{out[0].data(),out[1].data()};
    AudioBusBuffers ib{},ob{};
    ib.numChannels=ob.numChannels=2;
    if constexpr(f32) { ib.channelBuffers32=ip.data(); ob.channelBuffers32=op.data(); }
    else { ib.channelBuffers64=ip.data(); ob.channelBuffers64=op.data(); }
    ProcessData data{};
    data.processMode=kOffline; data.symbolicSampleSize=format;
    data.numInputs=data.numOutputs=1; data.inputs=&ib; data.outputs=&ob;
    data.numSamples=frames;
    std::array<double,2> z{};
    auto physical=[](unsigned index,double n) {
        const auto& c=controls[index];
        return n==c.normalizedDefault?c.initial:c.logarithmic?c.low*std::pow(c.high/c.low,n):c.low+(c.high-c.low)*n;
    };
    ParameterChanges changes(static_cast<int32>(controlCount));
    for(int pass=0;pass<12;++pass) {
        const bool quiet=pass>=8;
        ib.silenceFlags=quiet?3:2;
        for(std::size_t i=0;i<count;++i) {
            in[0][i]=T(.4*std::sin(.123*double(std::size_t(pass)*count+i)));
            in[1][i]=T(.2); // flagged silent; host memory may contain stale samples
        }
        if(pass==1) in[0][0]=std::numeric_limits<T>::quiet_NaN();
        changes.clearQueue();
        if(pass==2) {
            for(unsigned i=0;i<controlCount;++i) {
                int32 index=0;auto* queue=changes.addParameterData(controls[i].id,index);
                require(queue&&queue->addPoint(frames/2,.25+.2*i,index)==kResultOk,"Host automation point");
            }
        }
        if(pass==4) { values={.6,.5,.4};plugin.preset(values); }
        data.inputParameterChanges=pass==2?&changes:nullptr;
        require(plugin.audio->process(data)==kResultOk,"Process loaded binary");
        require((ob.silenceFlags&2)!=0,"Incorrect right-channel silence flag");
        for(std::size_t i=0;i<count;++i) {
          if(pass==2&&i==count/2)values={.25,.45,.65};
          const auto gain=std::pow(10.,physical(0,values[0])/20.);
          const auto coef=-std::expm1(-6.283185307179586*std::min(physical(1,values[1]),rate*.49)/rate);
          const auto drive=physical(2,values[2]);
          for(unsigned c=0;c<2;++c) {
            const double raw=(ib.silenceFlags&(uint64{1}<<c))?0.:double(in[c][i]);
            const auto x=std::isfinite(raw)?raw:0.;
            z[c]+=coef*(x*gain-z[c]);
            if(std::abs(z[c])<1e-30) z[c]=0;
            const auto expected=T(std::tanh(z[c]*drive)/std::tanh(drive));
            require(std::isfinite(out[c][i]),"Nonfinite output");
            require(std::abs(double(out[c][i])-double(expected))<(f32?1e-6:1e-12),"Reference mismatch");
          }
        }
    }
    data.inputParameterChanges=nullptr;
    data.numSamples=0;
    require(plugin.audio->process(data)==kResultOk,"Zero-frame flush");
    plugin.stop();
    plugin.state();
}

int main(int argc,char** argv) {
    if(argc!=3) return EXIT_FAILURE;
    try {
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        HostApplication context;
        PluginContextFactory::instance().setPluginContext(&context);
        {
            Instance plugin(argv[1]);
            plugin.state();
            for(double rate:{1000.,1234.568,44100.,48000.,96000.,192000.,384000.,1234567.8,2000000.})
                for(int32 block:{1,17,256,1024}) {
                    check<float>(plugin,rate,block);
                    check<double>(plugin,rate,block);
                }
            plugin.state();
            verifyEditor(plugin);
            spacer_capture::captureScales(*plugin.controller,std::filesystem::path(argv[2])/"forge",600,340);
        }
        PluginContextFactory::instance().setPluginContext(nullptr);
        std::cout<<"PASS: loaded VST3, 72 rate/block/precision cases, host automation, active preset restore, zero latency, silent-input tails, real editor captures\n";
        return EXIT_SUCCESS;
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return EXIT_FAILURE;
    }
}
