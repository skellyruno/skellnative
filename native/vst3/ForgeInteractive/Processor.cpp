#include "InteractiveContract.h"
#include "AudioBufferContract.h"
#include "GeneratedControls.h"
#include "GeneratedIdentity.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "public.sdk/source/vst/vstaudioeffect.h"
#include <mutex>
#include <vector>
#include <type_traits>

#ifdef FORGE_HYBRID_LAYOUT
#include "HybridHostApi.h"
#else
extern "C" {
void* forge_create(double) noexcept;
void forge_destroy(void*) noexcept;
int forge_automate32(void*,const float* const*,float* const*,unsigned,std::size_t,const ForgeEvent*,unsigned) noexcept;
int forge_automate64(void*,const double* const*,double* const*,unsigned,std::size_t,const ForgeEvent*,unsigned) noexcept;
}
#endif

namespace Skelly::ForgeInteractive {
using namespace Steinberg;
using namespace Steinberg::Vst;
using namespace forge_generated;
static DECLARE_UID(kProcessor,FORGE_PROCESSOR_UID_0,FORGE_PROCESSOR_UID_1,FORGE_PROCESSOR_UID_2,FORGE_PROCESSOR_UID_3);
static DECLARE_UID(kController,FORGE_CONTROLLER_UID_0,FORGE_CONTROLLER_UID_1,FORGE_CONTROLLER_UID_2,FORGE_CONTROLLER_UID_3);
using Codec=forgehost::State<controlCount>;
using Values=Codec::Values;
inline Values defaults() noexcept {
    Values v{};for(std::size_t i=0;i<controlCount;++i)v[i]=controls[i].normalizedDefault;return v;
}
inline int indexOf(ParamID id) noexcept {
    for(std::size_t i=0;i<controlCount;++i)if(controls[i].id==id)return static_cast<int>(i);return -1;
}
inline bool readState(IBStream* stream,Values& values) {
    Codec::Bytes bytes{};int32 n=0;
    return stream&&stream->read(bytes.data(),static_cast<int32>(bytes.size()),&n)==kResultOk
        &&n==static_cast<int32>(bytes.size())&&Codec::decode(bytes,forgeFingerprint,values);
}
inline bool writeState(IBStream* stream,const Values& values) {
    auto bytes=Codec::encode(values,forgeFingerprint);int32 n=0;
    return stream&&stream->write(bytes.data(),static_cast<int32>(bytes.size()),&n)==kResultOk&&n==static_cast<int32>(bytes.size());
}

class Processor final:public AudioEffect {
public:
    Processor():current_(defaults()) {
        setControllerClass(FUID::fromTUID(kController));
        applied_.store(pending_.publish(current_));
        published_.publish(current_);
    }
    ~Processor() override { releaseGraph(); }
    tresult PLUGIN_API initialize(FUnknown* context) override {
        const auto result=AudioEffect::initialize(context);if(result!=kResultOk)return result;
        addAudioInput(STR16("Input"),SpeakerArr::kStereo);addAudioOutput(STR16("Output"),SpeakerArr::kStereo);
        return kResultOk;
    }
    tresult PLUGIN_API setBusArrangements(SpeakerArrangement* in,int32 ni,SpeakerArrangement* out,int32 no) override {
        if(!in||!out||ni!=1||no!=1||*in!=SpeakerArr::kStereo||*out!=SpeakerArr::kStereo)return kResultFalse;
        return AudioEffect::setBusArrangements(in,ni,out,no);
    }
    tresult PLUGIN_API canProcessSampleSize(int32 size) override {return size==kSample32||size==kSample64?kResultTrue:kResultFalse;}
    tresult PLUGIN_API setupProcessing(ProcessSetup& setup) override {
        if(setup.maxSamplesPerBlock<=0||setup.maxSamplesPerBlock>1048576||
           (setup.symbolicSampleSize!=kSample32&&setup.symbolicSampleSize!=kSample64))return kInvalidArgument;
#ifdef FORGE_HYBRID_LAYOUT
        // Reject unsupported rates before mutating the SDK setup or releasing
        // a previously valid graph; the pinned pitch backend clamps internally.
        if(!std::isfinite(setup.sampleRate)||setup.sampleRate<8000.||setup.sampleRate>192000.)return kResultFalse;
#endif
        const auto result=AudioEffect::setupProcessing(setup);
        if(result!=kResultOk)return result;
        if(!prepare()){releaseGraph();return kResultFalse;}
        return kResultOk;
    }
    tresult PLUGIN_API setActive(TBool active) override {
        if(active&&!graph_&&!prepare())return kResultFalse;
        const auto result=AudioEffect::setActive(active);
        if(!active&&result==kResultOk)releaseGraph();
        return result;
    }
    tresult PLUGIN_API setProcessing(TBool) override{return kResultOk;}
    uint32 PLUGIN_API getLatencySamples() override{return latency_.load();}
    uint32 PLUGIN_API getTailSamples() override{return kInfiniteTail;}
    tresult PLUGIN_API setState(IBStream* stream) override {
        Values next{};if(!readState(stream,next))return kResultFalse;
        std::lock_guard<std::mutex> lock(stateWriters_);pending_.publish(next);return kResultOk;
    }
    tresult PLUGIN_API getState(IBStream* stream) override {
        std::lock_guard<std::mutex> lock(stateWriters_);
        Values next{};std::uint64_t version=0;
        // The state writer is serialized here; only published_ can be busy.
        if(!pending_.read(next,version))return kResultFalse;
        if(version==applied_.load()) {
            bool ok=false;for(int i=0;i<32&&!ok;++i)ok=published_.read(next,version);
            if(!ok)return kResultFalse;
        }
        return writeState(stream,next)?kResultOk:kResultFalse;
    }
    tresult PLUGIN_API process(ProcessData& data) override {
        if(data.numSamples<0||(data.symbolicSampleSize!=kSample32&&data.symbolicSampleSize!=kSample64))return kInvalidArgument;
        const auto frames=static_cast<std::size_t>(data.numSamples);
        if(frames&&(!graph_||data.numSamples>processSetup.maxSamplesPerBlock||data.symbolicSampleSize!=processSetup.symbolicSampleSize||
                    !data.inputs||!data.outputs||data.numInputs!=1||data.numOutputs!=1))return kInvalidArgument;
        const bool inactive=frames&&data.inputs[0].numChannels==0&&data.outputs[0].numChannels==0;
        if(frames&&!inactive&&(data.inputs[0].numChannels!=2||data.outputs[0].numChannels!=2))return kInvalidArgument;
        events_.clear();
        Values requested{};std::uint64_t version=0;
        const bool restore=pending_.read(requested,version)&&version!=applied_.load();
        if(restore)for(std::size_t i=0;i<controlCount;++i)
            if(!events_.add({0,controls[i].id,requested[i]},frames))return kInvalidArgument;
        if(auto* changes=data.inputParameterChanges) {
            const auto count=changes->getParameterCount();if(count<0||count>1024)return kInvalidArgument;
            std::array<bool,controlCount> seen{};
            for(int32 q=0;q<count;++q) {
                auto* queue=changes->getParameterData(q);if(!queue)return kInvalidArgument;
                const auto id=queue->getParameterId();const auto index=indexOf(id);if(index<0)continue;
                if(seen[index])return kInvalidArgument;seen[index]=true;
                const auto n=queue->getPointCount();if(n<0||n>4096)return kInvalidArgument;
                int32 previous=-1;
                for(int32 j=0;j<n;++j) {
                    int32 at=0;ParamValue value=0;
                    if(queue->getPoint(j,at,value)!=kResultOk||at<0||at<previous||
                       static_cast<std::size_t>(at)>frames||!std::isfinite(value))return kInvalidArgument;
                    if(!events_.add({static_cast<std::uint32_t>(at),id,std::clamp(value,0.,1.)},frames))return kInvalidArgument;
                    previous=at;
                }
            }
        }
        const auto* sorted=events_.sort();const auto n=events_.count();
        bool ok=true;
        if(!frames) {
            if(graph_)ok=forge_automate64(graph_,nullptr,nullptr,2,0,sorted,n)==1;
        } else if(inactive) {
            // No audio buses active: retain DSP history and consume parameter
            // changes, rather than reading absent host buffers.
            for(unsigned i=0;i<n&&ok;++i) {
                ForgeEvent e=sorted[i];e.offset=0;
                ok=forge_automate64(graph_,nullptr,nullptr,2,0,&e,1)==1;
            }
        } else {
            auto& in=data.inputs[0];auto& out=data.outputs[0];std::uint64_t silence=0;
            ok=data.symbolicSampleSize==kSample32
                ?render(in.channelBuffers32,out.channelBuffers32,frames,in.silenceFlags,silence,zeros32_,sorted,n)
                :render(in.channelBuffers64,out.channelBuffers64,frames,in.silenceFlags,silence,zeros64_,sorted,n);
            if(ok)out.silenceFlags=silence;
        }
        if(!ok)return kInvalidArgument;
        if(n) {
            for(unsigned i=0;i<n;++i)current_[static_cast<std::size_t>(indexOf(sorted[i].id))]=sorted[i].value;
            published_.publish(current_);
        }
        if(restore)applied_.store(version);
        return kResultOk;
    }
private:
    void releaseGraph() noexcept {if(graph_)forge_destroy(graph_);graph_=nullptr;}
    bool prepare() noexcept {
        const auto frames=static_cast<std::size_t>(processSetup.maxSamplesPerBlock);
        if(!frames||frames>1048576)return false;
        try {
            std::vector<float> a(frames,0.f);std::vector<double> b(frames,0.);
#ifdef FORGE_HYBRID_LAYOUT
            auto* next=forge_host_create(processSetup.sampleRate,frames);
#else
            auto* next=forge_create(processSetup.sampleRate);
#endif
            if(!next)return false;
            std::array<ForgeEvent,controlCount> initial{};
            Values v=current_;std::uint64_t version=0;
            const bool restore=pending_.read(v,version)&&version!=applied_.load();
            if(!restore)v=current_;
            for(std::size_t i=0;i<controlCount;++i)initial[i]={0,controls[i].id,v[i]};
            if(!forge_automate64(next,nullptr,nullptr,2,0,initial.data(),static_cast<unsigned>(initial.size()))) {
                forge_destroy(next);return false;
            }
            releaseGraph();graph_=next;zeros32_.swap(a);zeros64_.swap(b);current_=v;published_.publish(v);
#ifdef FORGE_HYBRID_LAYOUT
            latency_.store(forge_host_latency(graph_));
#endif
            if(restore)applied_.store(version);
            return true;
        }catch(...){return false;}
    }
    template<class T>
    bool render(T* const* in,T* const* out,std::size_t frames,std::uint64_t silent,std::uint64_t& outputSilent,
                const std::vector<T>& zeros,const ForgeEvent* e,unsigned n) noexcept {
        if(frames>zeros.size()||!out||!out[0]||!out[1]||out[0]==out[1])return false;
        const T* source[2]{};
        for(unsigned c=0;c<2;++c) {
            source[c]=(silent&(std::uint64_t{1}<<c))?zeros.data():(in?in[c]:nullptr);
        }
        if(!forgehost::stereoBuffers(source,out,frames))return false;
        int ok=0;
        if constexpr(std::is_same_v<T,float>)ok=forge_automate32(graph_,source,out,2,frames,e,n);
        else ok=forge_automate64(graph_,source,out,2,frames,e,n);
        if(!ok)return false;
        outputSilent=0;for(unsigned c=0;c<2;++c)
            if(std::all_of(out[c],out[c]+frames,[](T x){return x==T(0);}))outputSilent|=std::uint64_t{1}<<c;
        return true;
    }
    std::atomic<uint32> latency_{0};
    void* graph_=nullptr;
    std::vector<float> zeros32_;std::vector<double> zeros64_;
    Values current_{};
    forgehost::Snapshot<controlCount> pending_,published_;
    std::atomic<std::uint64_t> applied_{0};
    std::mutex stateWriters_; // never touched by process()
    forgehost::Events<4096> events_;
};
FUnknown* createProcessor(void*){return static_cast<IAudioProcessor*>(new Processor());}
} // namespace Skelly::ForgeInteractive
