#pragma once
// Loaded VST3 evidence, not the separately compiled reference. Only invoked
// by the catalog job. Tight-loop callback timing is not a paced DAW deadline test.
#include <iomanip>
#include <thread>
static void catalogEvidence(Instance& plugin,const Codec::Values& defaults,const std::filesystem::path& dir){
    std::filesystem::create_directories(dir);
    std::ofstream report(dir/"stress.csv"),missed(dir/"deadline-exceedances.csv");
    require(bool(report)&&bool(missed),"Open timing evidence");
    report<<"rate,block,frames,callbacks,deadline_us,median_us,p99_us,max_us,deadline_exceedances,peak,thread_cpu_ms_including_harness\n";
    missed<<"rate,block,callback,elapsed_us\n";
    constexpr double pi=3.14159265358979323846;
    auto cpu=[](){
        FILETIME creation{},exit{},kernel{},user{};
        require(GetThreadTimes(GetCurrentThread(),&creation,&exit,&kernel,&user)!=0,"Get thread CPU times");
        auto ticks=[](FILETIME t){return (std::uint64_t(t.dwHighDateTime)<<32)|t.dwLowDateTime;};
        return ticks(kernel)+ticks(user);
    };
    for(const auto rate:{48000.,96000.}){
        const int32 block=rate==48000.?64:128;
        plugin.preset(defaults);plugin.start(rate,block,kSample32,kRealtime);
        std::vector<float> l(block),r(block),a(block),b(block);
        float* ip[]{l.data(),r.data()};float* op[]{a.data(),b.data()};
        AudioBusBuffers ib{},ob{};ib.numChannels=ob.numChannels=2;ib.channelBuffers32=ip;ob.channelBuffers32=op;
        ProcessData data{};data.processMode=kRealtime;data.symbolicSampleSize=kSample32;data.numSamples=block;
        data.numInputs=data.numOutputs=1;data.inputs=&ib;data.outputs=&ob;
        ParameterChanges changes(static_cast<int32>(controlCount));
        const int count=static_cast<int>(60.*rate/block);
        std::vector<double> timings;timings.reserve(count);
        double peak=0.;const auto beginCPU=cpu();
        const double deadline=1e6*block/rate;
        unsigned misses=0;
        for(int pass=0;pass<count;++pass){
            changes.clearQueue();data.inputParameterChanges=nullptr;ib.silenceFlags=0;
            for(int i=0;i<block;++i){
                const double s=(double(pass)*block+i)/rate;
                const double phase=s-std::floor(s*2.)*.5;
                const double env=std::exp(-phase*12.);
                const double x=(pass%1024<100)?0.:.24*std::sin(2*pi*173*s)+.38*env*std::sin(2*pi*87*s);
                l[i]=static_cast<float>(x);r[i]=static_cast<float>(.73*x+.11*std::sin(2*pi*311*s));
            }
            if(pass%251==0){
                for(unsigned i=0;i<controlCount;++i){
                    int32 q=0;auto* queue=changes.addParameterData(controls[i].id,q);
                    const double value=((pass/251+i)%2)?.15:.85;
                    require(queue&&queue->addPoint(block/2,value,q)==kResultOk,"Stress automation queue");
                }
                data.inputParameterChanges=&changes;
            }
            const auto begin=std::chrono::steady_clock::now();
            const auto ok=plugin.audio->process(data);
            const double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-begin).count();
            require(ok==kResultOk,"Stress loaded callback");
            timings.push_back(us);
            if(us>deadline){++misses;missed<<rate<<','<<block<<','<<pass<<','<<std::setprecision(12)<<us<<'\n';}
            for(int i=0;i<block;++i){
                require(std::isfinite(a[i])&&std::isfinite(b[i]),"Stress nonfinite output");
                peak=std::max({peak,std::abs(double(a[i])),std::abs(double(b[i]))});
                require(peak<=32.,"Stress output exceeded runtime headroom");
            }
        }
        const double cpuMs=(cpu()-beginCPU)/10000.;
        std::sort(timings.begin(),timings.end());
        report<<std::setprecision(12)<<rate<<','<<block<<','<<std::uint64_t(count)*block<<','<<count<<','<<deadline<<','
              <<timings[count/2]<<','<<timings[static_cast<std::size_t>(.99*(count-1))]<<','<<timings.back()<<','<<misses<<','<<peak<<','<<cpuMs<<'\n';
        std::cout<<"CATALOG STRESS "<<rate<<" frames "<<std::uint64_t(count)*block<<" callbacks "<<count
                 <<" deadline exceedances "<<misses<<" max us "<<timings.back()<<" peak "<<peak<<'\n';
        plugin.stop();plugin.state();
    }
    require(bool(report)&&bool(missed),"Write timing evidence");
    // Six seconds of deterministic synthetic tonal/percussive audio followed
    // by a two-second tail. Native rendered outputs, not mockups/recordings.
    constexpr int32 block=256;constexpr double rate=48000.;
    const int blocks=static_cast<int>(8.*rate/block);
    plugin.preset(defaults);plugin.start(rate,block,kSample32);
    std::vector<float> l(block),r(block),a(block),b(block);
    float* ip[]{l.data(),r.data()};float* op[]{a.data(),b.data()};
    AudioBusBuffers ib{},ob{};ib.numChannels=ob.numChannels=2;ib.channelBuffers32=ip;ob.channelBuffers32=op;
    ProcessData data{};data.processMode=kOffline;data.symbolicSampleSize=kSample32;data.numSamples=block;
    data.numInputs=data.numOutputs=1;data.inputs=&ib;data.outputs=&ob;
    std::ofstream dry(dir/"dry.f32",std::ios::binary),wet(dir/"wet.f32",std::ios::binary);
    require(bool(dry)&&bool(wet),"Open native render");
    for(int pass=0;pass<blocks;++pass){
        for(int i=0;i<block;++i){
            const double sec=(double(pass)*block+i)/rate;
            const double phase=sec-std::floor(sec*2.)*.5;
            const double f=sec<2.?110.:sec<4.?146.832:196.;
            const double pluck=.34*std::exp(-phase*15.)*std::sin(2*pi*90*phase);
            const double chord=.16*std::sin(2*pi*f*sec)+.075*std::sin(2*pi*2*f*sec)+.045*std::sin(2*pi*3*f*sec);
            const double env=std::min(1.,phase*150.)*std::exp(-phase*3.);
            l[i]=sec<6.?static_cast<float>((pluck+chord)*env):0.f;
            r[i]=sec<6.?static_cast<float>((pluck*.8+chord*.7+.06*std::sin(2*pi*1.5*f*sec))*env):0.f;
        }
        require(plugin.audio->process(data)==kResultOk,"Native demo callback");
        for(int i=0;i<block;++i){
            require(std::isfinite(a[i])&&std::isfinite(b[i]),"Native demo finite");
            const float x[]{l[i],r[i]},y[]{a[i],b[i]};
            dry.write(reinterpret_cast<const char*>(x),sizeof(x));wet.write(reinterpret_cast<const char*>(y),sizeof(y));
        }
    }
    require(bool(dry)&&bool(wet),"Write native render");
    plugin.stop();plugin.state();
    std::cout<<"PASS catalog evidence: native synthetic A/B and 120 seconds processed audio (unpaced)\n";
}


// Diagnostic-host-only timer. No global timer-resolution or priority changes.
// If high-resolution waitable timers are unavailable, retain the old wait
// strategy and count every fallback. Never skip late cycles.
class CatalogWait {
    HANDLE timer_=nullptr;
    unsigned fallback_=0;
public:
    CatalogWait() noexcept {
        timer_=CreateWaitableTimerExW(nullptr,nullptr,0x00000002u,TIMER_ALL_ACCESS);
    }
    ~CatalogWait(){if(timer_)CloseHandle(timer_);}
    CatalogWait(const CatalogWait&)=delete;
    CatalogWait& operator=(const CatalogWait&)=delete;
    const char* mode()const noexcept{return timer_?"high_resolution_waitable_timer":"sleep_until_fallback";}
    unsigned fallback()const noexcept{return fallback_;}
    void until(std::chrono::steady_clock::time_point due){
        using Clock=std::chrono::steady_clock;
        const auto now=Clock::now();
        if(now>=due)return;
        if(timer_){
            const auto units=std::chrono::duration_cast<std::chrono::duration<long long,std::ratio<1,10000000>>>(due-now).count();
            LARGE_INTEGER delay{};delay.QuadPart=-std::max<long long>(1,units);
            if(SetWaitableTimer(timer_,&delay,0,nullptr,nullptr,FALSE)&&WaitForSingleObject(timer_,INFINITE)==WAIT_OBJECT_0){
                // A sub-tick early wake is still accounted for; do not
                // start processing a block before its requested boundary.
                if(Clock::now()>=due)return;
                LARGE_INTEGER tail{};tail.QuadPart=-1;
                if(SetWaitableTimer(timer_,&tail,0,nullptr,nullptr,FALSE)&&WaitForSingleObject(timer_,INFINITE)==WAIT_OBJECT_0&&Clock::now()>=due)return;
            }
        }
        ++fallback_;std::this_thread::sleep_until(due);
    }
};

// Separately track work time, wake lateness and completion deadline for
// three simultaneously prepared instances of the actual loaded plugin.
// No busy-waiting or process-wide timer/priority changes.
static void catalogPaced(const char* binary,const Codec::Values& defaults,const std::filesystem::path& dir){
    using Clock=std::chrono::steady_clock;
    std::ofstream report(dir/"paced.csv"),missed(dir/"paced-exceedances.csv");
    require(bool(report)&&bool(missed),"Open paced evidence");
    report<<"rate,block,instances,cycles,frames_per_instance,period_us,work_p50_us,work_p99_us,work_max_us,wake_p99_us,wake_max_us,work_exceedances,completion_exceedances,peak,timer_mode,fallback_waits\n";
    missed<<"rate,block,cycle,wake_late_us,work_us,completion_late_us,thread_cycles,automation\n";
    for(double rate:{48000.,96000.}){
        const int32 block=rate==48000.?256:128;
        Instance a(binary),b(binary),c(binary);
        Instance* instances[]{&a,&b,&c};
        const int count=static_cast<int>(5.*rate/block);
        CatalogWait waiter;
        std::vector<float> l(block),r(block),ol(block),orr(block);
        float* ip[]{l.data(),r.data()};float* op[]{ol.data(),orr.data()};
        AudioBusBuffers ib{},ob{};ib.numChannels=ob.numChannels=2;ib.channelBuffers32=ip;ob.channelBuffers32=op;
        ProcessData data{};data.processMode=kRealtime;data.symbolicSampleSize=kSample32;data.numSamples=block;
        data.numInputs=data.numOutputs=1;data.inputs=&ib;data.outputs=&ob;
        for(unsigned j=0;j<3;++j){
            auto values=defaults;
            if(j)for(auto& v:values)v=j==1?.2:.8;
            instances[j]->preset(values);instances[j]->start(rate,block,kSample32,kRealtime);
        }
        ParameterChanges changes(static_cast<int32>(controlCount));
        const double period=1e6*block/rate;
        std::vector<double> work,wake;work.reserve(count);wake.reserve(count);
        unsigned workMiss=0,completionMiss=0;double peak=0.;
        const auto origin=Clock::now()+std::chrono::milliseconds(20);
        for(int cycle=0;cycle<count;++cycle){
            // Absolute schedule: no drift accumulation. Late cycles are
            // retained, not skipped. This is a diagnostic host, not a DAW.
            const auto due=origin+std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(double(cycle)*block/rate));
            const auto endDue=origin+std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(double(cycle+1)*block/rate));
            waiter.until(due);
            const auto woke=Clock::now();
            const double wakeUs=std::max(0.,std::chrono::duration<double,std::micro>(woke-due).count());
            for(int i=0;i<block;++i){
                const double sec=(double(cycle)*block+i)/rate;
                const double x=.22*std::sin(6.283185307179586*173.*sec)+.12*std::sin(6.283185307179586*419.*sec);
                l[i]=static_cast<float>(x);r[i]=static_cast<float>(x*.65);
            }
            changes.clearQueue();data.inputParameterChanges=nullptr;ib.silenceFlags=0;
            const bool automated=cycle%19==0;
            if(automated){
                for(unsigned i=0;i<controlCount;++i){
                    int32 q=0;auto* queue=changes.addParameterData(controls[i].id,q);
                    const auto v=((cycle/19+i)%2)?.15:.85;
                    require(queue&&queue->addPoint(block/2,v,q)==kResultOk,"Paced automation");
                }
                data.inputParameterChanges=&changes;
            }
            // QueryThreadCycleTime is a diagnostic counter, not convertible
            // directly into elapsed CPU time or definitive preemption proof.
            ULONG64 before=0,after=0;
            require(QueryThreadCycleTime(GetCurrentThread(),&before)!=0,"Paced CPU cycles before");
            const auto start=Clock::now();
            for(auto* p:instances){
                ob.silenceFlags=0;
                require(p->audio->process(data)==kResultOk,"Paced loaded callback");
                for(int i=0;i<block;++i){
                    require(std::isfinite(ol[i])&&std::isfinite(orr[i]),"Paced nonfinite");
                    peak=std::max({peak,std::abs(double(ol[i])),std::abs(double(orr[i]))});
                    require(peak<=32.,"Paced output headroom");
                }
            }
            const auto finish=Clock::now();
            require(QueryThreadCycleTime(GetCurrentThread(),&after)!=0,"Paced CPU cycles after");
            const double workUs=std::chrono::duration<double,std::micro>(finish-start).count();
            const double lateUs=std::max(0.,std::chrono::duration<double,std::micro>(finish-endDue).count());
            work.push_back(workUs);wake.push_back(wakeUs);
            workMiss+=workUs>period;completionMiss+=lateUs>0.;
            if(workUs>period||lateUs>0.)
                missed<<rate<<','<<block<<','<<cycle<<','<<std::setprecision(12)<<wakeUs<<','<<workUs<<','<<lateUs<<','<<(after-before)<<','<<automated<<'\n';
        }
        for(auto* p:instances){p->stop();p->state();}
        std::sort(work.begin(),work.end());std::sort(wake.begin(),wake.end());
        const auto q=static_cast<std::size_t>(.99*(count-1));
        report<<std::setprecision(12)<<rate<<','<<block<<",3,"<<count<<','<<std::uint64_t(count)*block<<','<<period<<','
              <<work[count/2]<<','<<work[q]<<','<<work.back()<<','<<wake[q]<<','<<wake.back()<<','<<workMiss<<','<<completionMiss<<','<<peak<<','<<waiter.mode()<<','<<waiter.fallback()<<'\n';
        std::cout<<"CATALOG PACED "<<rate<<" 3 instances cycles "<<count<<" work misses "<<workMiss
                 <<" completion misses "<<completionMiss<<" work p99 us "<<work[q]<<" wake p99 us "<<wake[q]<<" timer "<<waiter.mode()<<" fallbacks "<<waiter.fallback()<<'\n';
    }
    require(bool(report)&&bool(missed),"Write paced evidence");
}


// Host-routed read-only VST3 output parameter, not a shared global.
// A second loaded instance processes silence; its meter must remain zero.
static void catalogMeter(const char* binary,Instance& plugin,const Codec::Values& defaults){
    constexpr int32 block=256;constexpr double rate=48000.;
    constexpr ParamID id=0x7fff0061u;
    plugin.preset(defaults);plugin.start(rate,block,kSample32);
    std::array<float,block> l{},r{},a{},b{};
    l.fill(.7f);r.fill(.07f);
    float* ip[]{l.data(),r.data()};float* op[]{a.data(),b.data()};
    AudioBusBuffers ib{},ob{};ib.numChannels=ob.numChannels=2;ib.channelBuffers32=ip;ob.channelBuffers32=op;
    ProcessData data{};data.processMode=kOffline;data.symbolicSampleSize=kSample32;data.numSamples=block;
    data.numInputs=data.numOutputs=1;data.inputs=&ib;data.outputs=&ob;
    ParameterChanges output(1);data.outputParameterChanges=&output;
    Instance silent(binary);silent.preset(defaults);silent.start(rate,block,kSample32);
    std::array<float,block> zero{},sa{},sb{};float* zp[]{zero.data(),zero.data()};float* sp[]{sa.data(),sb.data()};
    AudioBusBuffers sib{},sob{};sib.numChannels=sob.numChannels=2;sib.channelBuffers32=zp;sob.channelBuffers32=sp;
    ProcessData silence=data;silence.inputs=&sib;silence.outputs=&sob;ParameterChanges silentOutput(1);silence.outputParameterChanges=&silentOutput;
    double last=0.;
    for(int pass=0;pass<80;++pass){
        output.clearQueue();
        require(plugin.audio->process(data)==kResultOk,"Meter processing");
        require(output.getParameterCount()==1,"Missing meter queue");
        auto* q=output.getParameterData(0);require(q&&q->getParameterId()==id&&q->getPointCount()==1,"Meter queue contract");
        int32 at=0;ParamValue v=0;require(q->getPoint(0,at,v)==kResultOk&&at==block-1,"Meter position");
        const auto expected=std::clamp(-20.*std::log10(double(a.back())/l.back())/30.,0.,1.);
        require(std::abs(v-expected)<2e-6&&std::abs(a.back()/l.back()-b.back()/r.back())<2e-6,"Meter matches actual linked gain");
        require(plugin.controller->setParamNormalized(id,v)==kResultOk,"Host meter delivery");
        last=v;
        silentOutput.clearQueue();
        require(silent.audio->process(silence)==kResultOk&&silentOutput.getParameterCount()==1,"Separate silent meter queue");
        auto* sq=silentOutput.getParameterData(0);int32 sat=0;ParamValue sv=-1;
        require(sq&&sq->getPoint(0,sat,sv)==kResultOk&&sv==0.,"Instance meter isolation");
        require(silent.controller->setParamNormalized(id,sv)==kResultOk&&silent.controller->getParamNormalized(id)==0.,"Separate controller meter");
    }
    silent.stop();silent.state();
    require(last>.1&&std::abs(plugin.controller->getParamNormalized(id)-last)<1e-9,"Controller meter state");
    plugin.stop();plugin.state();
    std::cout<<"PASS actual VST3 gain reduction output and controller delivery "<<30.*last<<" dB\n";
}
