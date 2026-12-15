// Experimental headless native Snap. Unique DEV class IDs and native state.
#include "SnapParameters.h"
#include "../Source/ControlState.h"
#include "../Source/ControlAutomation.h"
#include "public.sdk/source/vst/vstaudioeffect.h"
#include "public.sdk/source/vst/vsteditcontroller.h"
#include "public.sdk/source/vst/vstparameters.h"
#include "public.sdk/source/main/pluginfactory_constexpr.h"
#include <atomic>
#include <array>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <immintrin.h>

namespace Skelly::NativeSnap {
using namespace Steinberg;
using namespace Steinberg::Vst;
#ifdef SKELLNATIVE_SNAP_LANG
static DECLARE_UID(kProcessor, 0x4E57B3CD,0x632B4C8F,0xB2D91378,0x5A02EF66);
static DECLARE_UID(kController, 0xE85D097C,0xAE134F62,0xAC745FB2,0x9036D128);
#define SKELL_SNAP_DEV_NAME "Skell Snap Lang DEV"
#else
static DECLARE_UID(kProcessor, 0x8623DB78,0xA9D7423F,0x9F25D7D6,0x08C92C14);
static DECLARE_UID(kController, 0xC5A7FBE6,0x5537491A,0xB6812F16,0xE47BD90C);
#define SKELL_SNAP_DEV_NAME "Skell Snap Native DEV"
#endif
constexpr char product[] = "audio.skell.snap.native.dev";
static_assert(std::atomic<float>::is_always_lock_free);
static_assert(std::atomic<int>::is_always_lock_free);

class Processor final : public AudioEffect {
public:
    Processor() {
        setControllerClass(FUID::fromTUID(kController));
        store(defaults());
    }
    tresult PLUGIN_API initialize(FUnknown* context) override {
        if (!skellnative::sdk::validControlTable(controls,controlCount)) return kInvalidArgument;
        const auto result=AudioEffect::initialize(context);
        if(result!=kResultOk) return result;
        addAudioInput(STR16("Input"),SpeakerArr::kStereo);
        addAudioOutput(STR16("Output"),SpeakerArr::kStereo);
        return kResultOk;
    }
    tresult PLUGIN_API setBusArrangements(SpeakerArrangement* in,int32 ni,SpeakerArrangement* out,int32 no) override {
        if(!in||!out||ni!=1||no!=1||*in!=*out||
           (*in!=SpeakerArr::kMono&&*in!=SpeakerArr::kStereo)) return kResultFalse;
        const auto result=AudioEffect::setBusArrangements(in,ni,out,no);
        if(result==kResultOk) channels_=SpeakerArr::getChannelCount(*in);
        return result;
    }
    tresult PLUGIN_API canProcessSampleSize(int32 size) override {
        return size==kSample32?kResultTrue:kResultFalse;
    }
    tresult PLUGIN_API setupProcessing(ProcessSetup& setup) override {
        if(setup.symbolicSampleSize!=kSample32||setup.maxSamplesPerBlock<=0) return kInvalidArgument;
        prepared_=false;
        decoded_.invalidate();
        try {
            if(!engine_.prepare(setup.sampleRate,channels_,decode(load()))) return kInvalidArgument;
        } catch(const std::bad_alloc&) {return kOutOfMemory;}
        const auto result=AudioEffect::setupProcessing(setup);
        prepared_=result==kResultOk;
        latency_.store(engine_.reportedLatency(),std::memory_order_relaxed);
        return result;
    }
    tresult PLUGIN_API setActive(TBool active) override {
        if(active) decoded_.invalidate();
        if(active&&prepared_&&!engine_.reset(decode(load()))) return kResultFalse;
        if(active&&prepared_) latency_.store(engine_.reportedLatency(),std::memory_order_relaxed);
        return AudioEffect::setActive(active);
    }
    tresult PLUGIN_API setProcessing(TBool) override {return kResultOk;}
    uint32 PLUGIN_API getLatencySamples() override {return static_cast<uint32>(latency_.load(std::memory_order_relaxed));}

    tresult PLUGIN_API process(ProcessData& data) override {
        if(data.numSamples<0||data.symbolicSampleSize!=kSample32) return kInvalidArgument;
        if(data.numSamples>0&&(!prepared_||data.numSamples>processSetup.maxSamplesPerBlock
            ||!data.inputs||!data.outputs||data.numInputs!=1||data.numOutputs!=1)) return kInvalidArgument;
        auto v=load();
        // Reference JUCE processor applies a single physical snapshot per block.
        // Validate all events, take the last value of each queue, then process once.
        if(!skellnative::vst3::processControlAutomation(data.inputParameterChanges,data.numSamples,controls,
                [&](std::size_t i,float value){v[i]=value;},[](int32,int32){})) return kInvalidArgument;
        const auto& physical=decoded_.get(v);
        if(!skellnative::snap_pilot::valid(physical)) return kInvalidArgument;
        if(data.numSamples==0) return applyIdle(v,physical);
        const auto& in=data.inputs[0];
        auto& out=data.outputs[0];
        if(in.numChannels==0&&out.numChannels==0) return applyIdle(v,physical);
        if(in.numChannels!=channels_||out.numChannels!=channels_||!out.channelBuffers32) return kInvalidArgument;
        for(int i=0;i<channels_;++i) {
            if(!out.channelBuffers32[i]) return kInvalidArgument;
            if(!(in.silenceFlags&(uint64{1}<<i))&&(!in.channelBuffers32||!in.channelBuffers32[i])) return kInvalidArgument;
        }
        if(channels_==2&&out.channelBuffers32[0]==out.channelBuffers32[1]) return kInvalidArgument;
        store(v);
        for(int i=0;i<channels_;++i) {
            auto* dest=out.channelBuffers32[i];
            if(in.silenceFlags&(uint64{1}<<i)) std::fill_n(dest,data.numSamples,0.f);
            else if(dest!=in.channelBuffers32[i]) std::memmove(dest,in.channelBuffers32[i],sizeof(float)*data.numSamples);
        }
        const auto fp=_mm_getcsr();
        _mm_setcsr(fp|0x8040u);
        const bool ok=engine_.process(out.channelBuffers32,channels_,data.numSamples,physical);
        _mm_setcsr(fp);
        if(!ok) return kResultFalse;
        latency_.store(engine_.reportedLatency(),std::memory_order_relaxed);
        // Dynamic host PDC notification is intentionally not called from process().
        // DEV qualification must add a message-thread restart protocol.
        out.silenceFlags=0;
        for(int i=0;i<channels_;++i) {
            auto* begin=out.channelBuffers32[i];
            if(std::all_of(begin,begin+data.numSamples,[](float x){return x==0.f;}))
                out.silenceFlags|=uint64{1}<<i;
        }
        return kResultOk;
    }
    tresult PLUGIN_API getState(IBStream* state) override {
        return skellnative::vst3::writeControlState(state,product,controls,
            [this](std::size_t i){return values_[i].load(std::memory_order_relaxed);});
    }
    tresult PLUGIN_API setState(IBStream* state) override {
        const auto restored=skellnative::vst3::readControlState(state,product,controls);
        if(!restored) return kResultFalse;
        store(*restored);return kResultOk;
    }
private:
    // Parameter-only process calls occur even when audio buses are inactive.
    // Update the prepared DSP snapshot on the processing thread, not the UI.
    // Host restart notification remains a distinct controller-thread task.
    tresult applyIdle(const Values& v,const Controls& physical) noexcept {
        if(prepared_) {
            if(!engine_.process(nullptr,channels_,0,physical)) return kResultFalse;
            latency_.store(engine_.reportedLatency(),std::memory_order_relaxed);
        }
        store(v);
        return kResultOk;
    }
    Values load() const noexcept {
        Values v{};
        for(std::size_t i=0;i<v.size();++i) v[i]=values_[i].load(std::memory_order_relaxed);
        return v;
    }
    void store(const Values& v) noexcept {
        for(std::size_t i=0;i<v.size();++i) values_[i].store(v[i],std::memory_order_relaxed);
    }
    skellnative::snap_pilot::Engine engine_;
    DecodedControls decoded_;
    std::array<std::atomic<float>,controlCount> values_{};
    std::atomic<int> latency_{0};
    int channels_=2;
    bool prepared_=false;
};

class SnapParameter final : public Parameter {
public:
    explicit SnapParameter(ControlIndex index):index_(index) {
        const auto& c=controls[index];
        copy(info.title,c.title);copy(info.units,c.units);
        info.id=c.id;info.flags=ParameterInfo::kCanAutomate;
        info.stepCount=c.steps;info.defaultNormalizedValue=normalized(index,c.initial);
        setNormalized(info.defaultNormalizedValue);
    }
    ParamValue toPlain(ParamValue n) const override {return plain(index_,static_cast<float>(n));}
    ParamValue toNormalized(ParamValue p) const override {return normalized(index_,static_cast<float>(p));}
    void toString(ParamValue n,String128 dest) const override {
        const auto value=toPlain(n);
        if(const auto* label=choiceLabel(index_,static_cast<int>(value+0.5))) {copy(dest,label);return;}
        char buf[64]{};
        std::snprintf(buf,sizeof buf,"%.2f",value);
        std::fill_n(dest,128,char16_t{});
        for(std::size_t i=0;buf[i];++i) dest[i]=static_cast<char16_t>(buf[i]);
    }
    bool fromString(const TChar* text,ParamValue& n) const override {
        if(!text) return false;
        if(controls[index_].steps) {
            for(int i=0;i<=controls[index_].steps;++i) {
                if(const auto* label=choiceLabel(index_,i); label&&std::u16string_view(text)==label) {
                    n=toNormalized(i);return true;
                }
            }
        }
        char buf[128]{};
        std::size_t i=0;
        for(;i<127&&text[i];++i) {if(text[i]>127) return false;buf[i]=static_cast<char>(text[i]);}
        if(text[i]) return false;
        char* end=nullptr;
        const float value=std::strtof(buf,&end);
        if(end==buf||*end||!std::isfinite(value)) return false;
        n=toNormalized(value);return true;
    }
private:
    static void copy(String128 dest,const char16_t* src) {
        std::fill_n(dest,128,char16_t{});
        std::copy_n(src,std::min(std::char_traits<char16_t>::length(src),std::size_t{127}),dest);
    }
    ControlIndex index_;
};

class Controller final : public EditController {
public:
    tresult PLUGIN_API initialize(FUnknown* context) override {
        const auto result=EditController::initialize(context);
        if(result!=kResultOk) return result;
        for(int i=0;i<controlCount;++i) parameters.addParameter(new SnapParameter(static_cast<ControlIndex>(i)));
        return kResultOk;
    }
    tresult PLUGIN_API setComponentState(IBStream* state) override {
        const auto v=skellnative::vst3::readControlState(state,product,controls);
        if(!v) return kResultFalse;
        for(std::size_t i=0;i<v->size();++i) setParamNormalized(controls[i].id,(*v)[i]);
        return kResultOk;
    }
};
FUnknown* createProcessor(void*) {return static_cast<IAudioProcessor*>(new Processor());}
FUnknown* createController(void*) {return static_cast<IEditController*>(new Controller());}
} // namespace Skelly::NativeSnap
using namespace Steinberg;
using namespace Steinberg::Vst;
BEGIN_FACTORY_DEF("Skell Audio","https://skellyr.uno","info@skellyr.uno",2)
DEF_CLASS(Skelly::NativeSnap::kProcessor,PClassInfo::kManyInstances,kVstAudioEffectClass,
    SKELL_SNAP_DEV_NAME,Vst::kDistributable,"Fx|Pitch Shift","0.1.0",kVstVersionString,Skelly::NativeSnap::createProcessor,nullptr)
DEF_CLASS(Skelly::NativeSnap::kController,PClassInfo::kManyInstances,kVstComponentControllerClass,
    SKELL_SNAP_DEV_NAME " Edit",0,"","0.1.0",kVstVersionString,Skelly::NativeSnap::createController,nullptr)
END_FACTORY
