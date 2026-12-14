#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "GeneratedIdentity.h"
#include "public.sdk/source/main/pluginfactory_constexpr.h"
namespace Skelly::ForgeInteractive {
#define FORGE_DECLARE_UID(name, ...) DECLARE_UID(name,__VA_ARGS__)
static FORGE_DECLARE_UID(kProcessor,FORGE_PROCESSOR_UID);
static FORGE_DECLARE_UID(kController,FORGE_CONTROLLER_UID);
#undef FORGE_DECLARE_UID
Steinberg::FUnknown* createProcessor(void*);
Steinberg::FUnknown* createController(void*);
}
using namespace Steinberg;using namespace Steinberg::Vst;
BEGIN_FACTORY_DEF("Skell Audio","https://skellyr.uno","info@skellyr.uno",2)
DEF_CLASS(Skelly::ForgeInteractive::kProcessor,PClassInfo::kManyInstances,kVstAudioEffectClass,
 "Skell Forge Interactive DEV",Vst::kDistributable,"Fx|Filter","0.1.0",kVstVersionString,Skelly::ForgeInteractive::createProcessor,nullptr)
DEF_CLASS(Skelly::ForgeInteractive::kController,PClassInfo::kManyInstances,kVstComponentControllerClass,
 "Skell Forge Interactive DEV Edit",0,"","0.1.0",kVstVersionString,Skelly::ForgeInteractive::createController,nullptr)
END_FACTORY
