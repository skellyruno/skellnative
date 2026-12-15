#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "GeneratedIdentity.h"
#include "public.sdk/source/main/pluginfactory_constexpr.h"
namespace Skelly::ForgeInteractive {
static DECLARE_UID(kProcessor,FORGE_PROCESSOR_UID_0,FORGE_PROCESSOR_UID_1,FORGE_PROCESSOR_UID_2,FORGE_PROCESSOR_UID_3);
static DECLARE_UID(kController,FORGE_CONTROLLER_UID_0,FORGE_CONTROLLER_UID_1,FORGE_CONTROLLER_UID_2,FORGE_CONTROLLER_UID_3);
Steinberg::FUnknown* createProcessor(void*);
Steinberg::FUnknown* createController(void*);
}
using namespace Steinberg;using namespace Steinberg::Vst;
#ifndef FORGE_PLUGIN_NAME
#define FORGE_PLUGIN_NAME "Skell Forge Interactive DEV"
#endif
BEGIN_FACTORY_DEF("Skell Audio","https://skellyr.uno","info@skellyr.uno",2)
DEF_CLASS(Skelly::ForgeInteractive::kProcessor,PClassInfo::kManyInstances,kVstAudioEffectClass,
 FORGE_PLUGIN_NAME,Vst::kDistributable,"Fx|Filter","0.1.0",kVstVersionString,Skelly::ForgeInteractive::createProcessor,nullptr)
DEF_CLASS(Skelly::ForgeInteractive::kController,PClassInfo::kManyInstances,kVstComponentControllerClass,
 FORGE_PLUGIN_NAME " Edit",0,"","0.1.0",kVstVersionString,Skelly::ForgeInteractive::createController,nullptr)
END_FACTORY
