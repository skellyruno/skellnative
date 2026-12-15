#pragma once
// Loaded VST3 evidence, not the separately compiled reference. Only invoked
// by the catalog job. Tight-loop callback timing is not a paced DAW deadline test.
#include <iomanip>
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
