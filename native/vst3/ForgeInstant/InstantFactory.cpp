#include "InstantContract.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "public.sdk/source/main/pluginfactory.h"
#include <mutex>
namespace Skelly::ForgeInteractive {
Steinberg::FUnknown* createProcessor(void*);
Steinberg::FUnknown* createController(void*);
}
using namespace Steinberg;using namespace Steinberg::Vst;
SMTG_EXPORT_SYMBOL IPluginFactory* PLUGIN_API GetPluginFactory(){
    if(!loadForgeContract())return nullptr;
    static std::mutex lock;
    std::lock_guard<std::mutex> guard(lock);
    if(gPluginFactory){gPluginFactory->addRef();return gPluginFactory;}
    try{
        auto* factory=new CPluginFactory(PFactoryInfo("Skell Audio","https://skellyr.uno","info@skellyr.uno",PFactoryInfo::kUnicode));
        TUID p{},c{};forgeProcessor.toTUID(p);forgeController.toTUID(c);
        const auto edit=forgeName+" Edit";
        PClassInfo2 processor(p,PClassInfo::kManyInstances,kVstAudioEffectClass,forgeName.c_str(),kDistributable,"Fx|Filter",nullptr,"0.1.0",kVstVersionString);
        PClassInfo2 controller(c,PClassInfo::kManyInstances,kVstComponentControllerClass,edit.c_str(),0,"",nullptr,"0.1.0",kVstVersionString);
        if(!factory->registerClass(&processor,Skelly::ForgeInteractive::createProcessor)||
           !factory->registerClass(&controller,Skelly::ForgeInteractive::createController)){factory->release();return nullptr;}
        gPluginFactory=factory;return factory;
    }catch(...){return nullptr;}
}
