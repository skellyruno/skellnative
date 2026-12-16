// Compare identical loaded graph/adapter bytes with and without custom layout.
// This is a layout-isolation and lifecycle test, not independent DSP discovery.
#include "InteractiveContract.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "public.sdk/source/common/memorystream.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/plugprovider.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <vector>
using namespace Steinberg;
using namespace Steinberg::Vst;
void require(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
#include "../tests/SpacerEditorCapture.h"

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


class Loaded {
    VST3::Hosting::Module::Ptr module_;
    IPtr<PlugProvider> provider_;
public:
    IPtr<IComponent> component;
    IPtr<IEditController> controller;
    IPtr<IAudioProcessor> audio;
    std::vector<ParameterInfo> params;
    explicit Loaded(const char* path){
        std::string error;
        module_=VST3::Hosting::Module::create(path,error);
        if(!module_)throw std::runtime_error(error);
        const auto& factory=module_->getFactory();
        for(const auto& info:factory.classInfos()){
            if(info.category()!=kVstAudioEffectClass)continue;
            require(!provider_,"Multiple audio effects");
            provider_=owned(new PlugProvider(factory,info));require(provider_->initialize(),"Initialize effect");
        }
        require(provider_!=nullptr,"Missing effect");
        component=provider_->getComponentPtr();controller=provider_->getControllerPtr();audio=FUnknownPtr<IAudioProcessor>(component);
        require(component&&controller&&audio,"Missing component");
        const auto count=controller->getParameterCount();require(count>0&&count<=25,"Unexpected parameter count");
        for(int32 i=0;i<count;++i){
            ParameterInfo info{};require(controller->getParameterInfo(i,info)==kResultOk,"Parameter metadata");
            if(info.flags&ParameterInfo::kCanAutomate)params.push_back(info);
        }
        require(!params.empty()&&params.size()<=24,"Unexpected automatable count");
    }
    std::vector<unsigned char> state(){
        MemoryStream stream;require(component->getState(&stream)==kResultOk,"Read state");
        require(stream.getSize()==static_cast<int64>(32+8*params.size()),"State bytes");
        require(stream.seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk,"Rewind state");
        std::vector<unsigned char> bytes(static_cast<std::size_t>(stream.getSize()));int32 n=0;
        require(stream.read(bytes.data(),static_cast<int32>(bytes.size()),&n)==kResultOk&&n==static_cast<int32>(bytes.size()),"State read");return bytes;
    }
    void restore(const std::vector<unsigned char>& bytes){
        MemoryStream s;int32 n=0;
        require(s.write(const_cast<unsigned char*>(bytes.data()),static_cast<int32>(bytes.size()),&n)==kResultOk&&n==static_cast<int32>(bytes.size()),"Write state");
        require(s.seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk&&component->setState(&s)==kResultOk,"Restore component");
        require(s.seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk&&controller->setComponentState(&s)==kResultOk,"Restore controller");
    }
    void start(double rate,int32 block,int32 format){
        SpeakerArrangement stereo=SpeakerArr::kStereo;
        require(audio->setBusArrangements(&stereo,1,&stereo,1)==kResultOk,"Stereo arrangement");
        require(component->activateBus(kAudio,kInput,0,true)==kResultOk&&component->activateBus(kAudio,kOutput,0,true)==kResultOk,"Activate buses");
        ProcessSetup setup{kOffline,format,block,rate};require(audio->setupProcessing(setup)==kResultOk,"Setup");
        require(component->setActive(true)==kResultOk&&audio->setProcessing(true)==kResultOk,"Activate");
    }
    void stop(){
        require(audio->setProcessing(false)==kResultOk&&component->setActive(false)==kResultOk,"Deactivate");
    }
};
static void editor(Loaded& p,const std::filesystem::path& dir){
    const auto count=static_cast<unsigned>(p.params.size());
    const int width=760,height=std::max(440,120+160*static_cast<int>((count+3)/4));
    auto host=owned(new GestureHost);require(p.controller->setComponentHandler(host.get())==kResultOk,"Set handler");
    {
        auto view=owned(p.controller->createView(ViewType::kEditor));require(bool(view),"Create view");
        ViewRect size{};require(view->getSize(&size)==kResultOk&&size.getWidth()==width&&size.getHeight()==height,"Custom dimensions");
        spacer_capture::Surface surface(width,height);require(view->attached(surface.window,kPlatformTypeHWND)==kResultOk,"Attach view");
        require(view->onSize(&size)==kResultOk,"Size view");
        spacer_capture::pump(30);const auto child=GetWindow(surface.window,GW_CHILD);require(child!=nullptr,"Editor child");
        for(unsigned i=0;i<count;++i){
            const auto id=p.params[i].id;const auto before=p.controller->getParamNormalized(id);const auto begins=host->begins;
            const unsigned slot=count-1-i;const int x=104+176*static_cast<int>(slot%4),y=128+160*static_cast<int>(slot/4);
            const int delta=before>.8?28:-28;
            SendMessageW(child,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
            SendMessageW(child,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(x,y+delta));
            SendMessageW(child,WM_LBUTTONUP,0,MAKELPARAM(x,y+delta));
            require(host->begins==begins+1&&host->ends==host->begins&&!host->active&&host->lastId==id&&host->lastValue!=before,"Repositioned real control gesture");
        }
        const auto begins=host->begins;
        SendMessageW(child,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(50,20));
        SendMessageW(child,WM_LBUTTONUP,0,MAKELPARAM(50,20));require(host->begins==begins,"Label generated gesture");
        require(view->removed()==kResultOk&&GetWindow(surface.window,GW_CHILD)==nullptr,"Remove editor");
    }
    require(p.controller->setComponentHandler(nullptr)==kResultOk,"Clear handler");
    spacer_capture::captureScales(*p.controller,dir/"layout",width,height);
}
template<class T> static void compare(Loaded& a,Loaded& b,const std::vector<unsigned char>& initial,double rate,int32 block){
    constexpr bool f32=std::is_same_v<T,float>;
    a.restore(initial);b.restore(initial);
    a.start(rate,block,f32?kSample32:kSample64);b.start(rate,block,f32?kSample32:kSample64);
    require(a.audio->getLatencySamples()==b.audio->getLatencySamples(),"Latency changed");
    std::vector<T> l(block),r(block),al(block),ar(block),bl(block),br(block);
    T* in[]{l.data(),r.data()},*outA[]{al.data(),ar.data()},*outB[]{bl.data(),br.data()};
    AudioBusBuffers input{},outputA{},outputB{};input.numChannels=outputA.numChannels=outputB.numChannels=2;
    if constexpr(f32){input.channelBuffers32=in;outputA.channelBuffers32=outA;outputB.channelBuffers32=outB;}
    else{input.channelBuffers64=in;outputA.channelBuffers64=outA;outputB.channelBuffers64=outB;}
    ProcessData d{};d.processMode=kOffline;d.symbolicSampleSize=f32?kSample32:kSample64;d.numSamples=block;
    d.numInputs=d.numOutputs=1;d.inputs=&input;
    ParameterChanges changes(static_cast<int32>(a.params.size()));
    for(int pass=0;pass<256;++pass){
        for(int i=0;i<block;++i){const double phase=.017*(static_cast<double>(pass)*block+i);l[i]=static_cast<T>(pass<224?.16*std::sin(phase):0.);r[i]=static_cast<T>(.71*l[i]);}
        if(pass==3)l[0]=std::numeric_limits<T>::quiet_NaN();
        changes.clearQueue();d.inputParameterChanges=nullptr;
        if(pass%17==0){
            for(unsigned k=0;k<a.params.size();++k){int32 index=0;auto* q=changes.addParameterData(a.params[k].id,index);
                require(q&&q->addPoint(block/2,.1+.1*((pass+k)%8),index)==kResultOk,"Add automation");}
            d.inputParameterChanges=&changes;
        }
        if(pass==128){a.restore(initial);b.restore(initial);}
        d.outputs=&outputA;require(a.audio->process(d)==kResultOk,"Process original");
        d.outputs=&outputB;require(b.audio->process(d)==kResultOk,"Process custom");
        require(outputA.silenceFlags==outputB.silenceFlags,"Silence flag changed");
        for(int i=0;i<block;++i)require(std::isfinite(al[i])&&std::isfinite(ar[i])&&
            std::memcmp(&al[i],&bl[i],sizeof(T))==0&&std::memcmp(&ar[i],&br[i],sizeof(T))==0,"Layout changed audio");
        if(pass%17==0||pass==128)require(a.state()==b.state(),"Layout changed serialized state");
    }
    a.stop();b.stop();require(a.state()==b.state(),"Final state differs");
}
int main(int argc,char** argv){
    if(argc!=4)return EXIT_FAILURE;
    try{
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        HostApplication context;PluginContextFactory::instance().setPluginContext(&context);
        {
            Loaded a(argv[1]),b(argv[2]);require(a.params.size()==b.params.size(),"Parameter count differs");
            for(unsigned i=0;i<a.params.size();++i){const auto& x=a.params[i];const auto& y=b.params[i];
                require(x.id==y.id&&x.flags==y.flags&&x.defaultNormalizedValue==y.defaultNormalizedValue,"Parameter contract changed");}
            const auto initial=a.state();require(initial==b.state(),"Initial state differs");
            editor(b,std::filesystem::path(argv[3]));b.restore(initial);
            for(double rate:{44100.,48000.,96000.,192000.})for(int32 block:{64,257}){
                compare<float>(a,b,initial,rate,block);compare<double>(a,b,initial,rate,block);}
        }
        PluginContextFactory::instance().setPluginContext(nullptr);
        std::cout<<"PASS: custom vs legacy layout isolation; 16 rate/block/precision lifecycle cases, 4096 paired callbacks, actual control gestures and five scale captures\n";
        return EXIT_SUCCESS;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return EXIT_FAILURE;}
}
