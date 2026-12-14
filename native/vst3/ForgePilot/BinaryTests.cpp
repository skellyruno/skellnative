// Independent host: load the compiled VST3, not its linked processor source.
#include "pluginterfaces/vst/ivstaudioprocessor.h"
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
            require(info.name()=="Skell Forge Graph DEV","Unexpected effect identity");
            provider_=owned(new PlugProvider(factory,info));
            require(provider_->initialize(),"Initialize plugin");
        }
        require(provider_!=nullptr,"Missing audio effect");
        component=provider_->getComponentPtr();
        controller=provider_->getControllerPtr();
        audio=FUnknownPtr<IAudioProcessor>(component);
        require(component&&controller&&audio,"Missing processor/controller");
        require(controller->getParameterCount()==0,"Fixed pilot must not expose fake controls");
    }
    void state() {
        MemoryStream state;
        require(component->getState(&state)==kResultOk,"Get state");
        require(state.getSize()>64,"Missing graph fingerprint");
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

template<class T> void check(Instance& plugin,double rate,int32 frames) {
    constexpr bool f32=std::is_same_v<T,float>;
    const auto format=f32?kSample32:kSample64;
    plugin.start(rate,frames,format);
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
    const auto gain=std::pow(10.,-6./20.);
    const auto coef=-std::expm1(-6.283185307179586*std::min(3500.,rate*.49)/rate);
    for(int pass=0;pass<12;++pass) {
        const bool quiet=pass>=8;
        ib.silenceFlags=quiet?3:2;
        for(std::size_t i=0;i<count;++i) {
            in[0][i]=T(.4*std::sin(.123*double(std::size_t(pass)*count+i)));
            in[1][i]=T(.2); // flagged silent; host memory may contain stale samples
        }
        if(pass==1) in[0][0]=std::numeric_limits<T>::quiet_NaN();
        require(plugin.audio->process(data)==kResultOk,"Process loaded binary");
        require((ob.silenceFlags&2)!=0,"Incorrect right-channel silence flag");
        for(unsigned c=0;c<2;++c) for(std::size_t i=0;i<count;++i) {
            const double raw=(ib.silenceFlags&(uint64{1}<<c))?0.:double(in[c][i]);
            const auto x=std::isfinite(raw)?raw:0.;
            z[c]+=coef*(x*gain-z[c]);
            if(std::abs(z[c])<1e-30) z[c]=0;
            const auto expected=T(std::tanh(z[c]*1.7)/std::tanh(1.7));
            require(std::isfinite(out[c][i]),"Nonfinite output");
            require(std::abs(double(out[c][i])-double(expected))<(f32?1e-6:1e-12),"Reference mismatch");
        }
    }
    data.numSamples=0;
    require(plugin.audio->process(data)==kResultOk,"Zero-frame flush");
    plugin.stop();
}

int main(int argc,char** argv) {
    if(argc!=2) return EXIT_FAILURE;
    try {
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
        }
        PluginContextFactory::instance().setPluginContext(nullptr);
        std::cout<<"PASS: loaded VST3, 72 rate/block/precision cases, state identity, zero latency, silent-input tails\n";
        return EXIT_SUCCESS;
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return EXIT_FAILURE;
    }
}
