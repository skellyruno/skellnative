#pragma once
#include "pluginterfaces/base/funknown.h"

namespace Skelly::NativeSpacer {
// Separate experimental class IDs. Never install this build over legacy Spacer.
#ifdef SKELLNATIVE_SPACER_LANG
static DECLARE_UID(kProcessorUID, 0x2C6E183A, 0x9B924FDB, 0xA84C1FD2, 0x59E63711);
static DECLARE_UID(kControllerUID, 0x7DB23EF1, 0xE9544CD8, 0xB80B47A6, 0x1E3CB5D2);
#define SKELL_SPACER_DEV_NAME "Skell Spacer Lang DEV"
#else
static DECLARE_UID(kProcessorUID, 0x0C6C714D, 0xBC9E4528, 0xA05AF80A, 0x2C219C48);
static DECLARE_UID(kControllerUID, 0xD692F31E, 0x5F754933, 0xA3B1B7F5, 0x82C49CB2);
#define SKELL_SPACER_DEV_NAME "Skell Spacer Native DEV"
#endif
} // namespace Skelly::NativeSpacer
