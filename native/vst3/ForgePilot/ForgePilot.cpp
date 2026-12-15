// Experimental fixed-prompt stereo effect. Separate DEV identity; no production migration.
#include "ForgePilotRuntime.h"
#include "pluginterfaces/base/ibstream.h"
#include "public.sdk/source/vst/vstaudioeffect.h"
#include "public.sdk/source/vst/vsteditcontroller.h"
#include "public.sdk/source/main/pluginfactory_constexpr.h"
#include <cstring>

namespace Skelly::ForgePilot {
using namespace Steinberg;
using namespace Steinberg::Vst;
static DECLARE_UID(kProcessor, 0xAB6D5BC7,0xECCE46B3,0xB9283206,0xE91163AB);
static DECLARE_UID(kController,0x4210A018,0xF7894A3B,0x95D639D9,0x162E2F0C);
// Immutable graph identity, not DSP history. Different prompts require new IDs.
constexpr char kState[] = "SKELLFORGE1:fc248acebfee90484f8c00d31be04bc32836cbcb76ed7b86d7dbe87694eeb3bf";
constexpr int32 stateBytes = static_cast<int32>(sizeof(kState)-1);
bool readState(IBStream* s) {
    char data[sizeof(kState)-1]{};
    int32 n=0;
    return s && s->read(data,stateBytes,&n)==kResultOk && n==stateBytes &&
           std::memcmp(data,kState,sizeof(data))==0;
}
bool writeState(IBStream* s) {
    char data[sizeof(kState)]{};
    std::memcpy(data,kState,sizeof(data));
    int32 n=0;
    return s && s->write(data,stateBytes,&n)==kResultOk && n==stateBytes;
}

class Processor final : public AudioEffect {
public:
    Processor() { setControllerClass(FUID::fromTUID(kController)); }
    tresult PLUGIN_API initialize(FUnknown* context) override {
        auto result=AudioEffect::initialize(context);
        if(result!=kResultOk) return result;
        addAudioInput(STR16("Input"),SpeakerArr::kStereo);
        addAudioOutput(STR16("Output"),SpeakerArr::kStereo);
        return kResultOk;
    }
    tresult PLUGIN_API setBusArrangements(SpeakerArrangement* in,int32 ni,SpeakerArrangement* out,int32 no) override {
        if(!in||!out||ni!=1||no!=1||*in!=SpeakerArr::kStereo||*out!=SpeakerArr::kStereo)
            return kResultFalse;
        return AudioEffect::setBusArrangements(in,ni,out,no);
    }
    tresult PLUGIN_API canProcessSampleSize(int32 size) override {
        return size==kSample32||size==kSample64?kResultTrue:kResultFalse;
    }
    tresult PLUGIN_API setupProcessing(ProcessSetup& setup) override {
        if(setup.maxSamplesPerBlock<=0 || (setup.symbolicSampleSize!=kSample32 && setup.symbolicSampleSize!=kSample64))
            return kInvalidArgument;
        const auto result=AudioEffect::setupProcessing(setup);
        if(result!=kResultOk) return result;
        if(!runtime_.prepare(setup.sampleRate,static_cast<std::size_t>(setup.maxSamplesPerBlock))) {
            runtime_.release(); return kResultFalse;
        }
        return kResultOk;
    }
    tresult PLUGIN_API setActive(TBool active) override {
        if(active&&!runtime_.ready()&&
           !runtime_.prepare(processSetup.sampleRate,static_cast<std::size_t>(processSetup.maxSamplesPerBlock)))
            return kResultFalse;
        const auto result=AudioEffect::setActive(active);
        if(!active&&result==kResultOk) runtime_.release();
        return result;
    }
    tresult PLUGIN_API setProcessing(TBool) override { return kResultOk; }
    uint32 PLUGIN_API getLatencySamples() override { return 0; }
    uint32 PLUGIN_API getTailSamples() override { return kInfiniteTail; }
    tresult PLUGIN_API process(ProcessData& data) override {
        if(data.numSamples<0 || (data.symbolicSampleSize!=kSample32 && data.symbolicSampleSize!=kSample64))
            return kInvalidArgument;
        if(data.numSamples==0) return kResultOk; // no mutable parameters
        if(!runtime_.ready() || data.numSamples>processSetup.maxSamplesPerBlock ||
           data.symbolicSampleSize!=processSetup.symbolicSampleSize ||
           !data.inputs||!data.outputs||data.numInputs!=1||data.numOutputs!=1)
            return kInvalidArgument;
        const auto& in=data.inputs[0]; auto& out=data.outputs[0];
        if(in.numChannels==0&&out.numChannels==0) return kResultOk;
        if(in.numChannels!=2||out.numChannels!=2) return kInvalidArgument;
        std::uint64_t silence=0;
        const auto frames=static_cast<std::size_t>(data.numSamples);
        const bool ok=data.symbolicSampleSize==kSample32
            ?runtime_.process(in.channelBuffers32,out.channelBuffers32,frames,in.silenceFlags,silence)
            :runtime_.process(in.channelBuffers64,out.channelBuffers64,frames,in.silenceFlags,silence);
        if(!ok) return kInvalidArgument;
        out.silenceFlags=silence;
        return kResultOk;
    }
    tresult PLUGIN_API getState(IBStream* s) override { return writeState(s)?kResultOk:kResultFalse; }
    tresult PLUGIN_API setState(IBStream* s) override { return readState(s)?kResultOk:kResultFalse; }
private:
    skellnative::ForgePilotRuntime runtime_;
};
// Fixed graph: intentionally no decorative/ineffective parameter or custom editor.
class Controller final : public EditController {
public:
    tresult PLUGIN_API setComponentState(IBStream* s) override { return readState(s)?kResultOk:kResultFalse; }
};
FUnknown* createProcessor(void*) { return static_cast<IAudioProcessor*>(new Processor()); }
FUnknown* createController(void*) { return static_cast<IEditController*>(new Controller()); }
} // namespace Skelly::ForgePilot

using namespace Steinberg;
using namespace Steinberg::Vst;
BEGIN_FACTORY_DEF("Skell Audio","https://skellyr.uno","info@skellyr.uno",2)
DEF_CLASS(Skelly::ForgePilot::kProcessor,PClassInfo::kManyInstances,kVstAudioEffectClass,
    "Skell Forge Graph DEV",Vst::kDistributable,"Fx|Filter","0.1.0",kVstVersionString,Skelly::ForgePilot::createProcessor,nullptr)
DEF_CLASS(Skelly::ForgePilot::kController,PClassInfo::kManyInstances,kVstComponentControllerClass,
    "Skell Forge Graph DEV Edit",0,"","0.1.0",kVstVersionString,Skelly::ForgePilot::createController,nullptr)
END_FACTORY
