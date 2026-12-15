#pragma once
#include "pluginterfaces/base/funknown.h"
#include "pluginterfaces/vst/vsttypes.h"
#include <SkellNative/Controls.h>

namespace Skelly::NativeGain {

// Prototype-only FUIDs. Do not reuse for any released Skelly product.
// Two independent UUID v4 identifiers generated for this test product.
static DECLARE_UID(kProcessorUID, 0xD74FB65B, 0xC388486F, 0xA8ACC80F, 0x23B6DA4E);
static DECLARE_UID(kControllerUID, 0x79BFB11F, 0xA5BD4C50, 0x9602ED4E, 0xC4E515D8);

using skellnative::sdk::NativeControl;
using skellnative::sdk::NativeControlFlags;
#include "GainControls.inc"

inline constexpr Steinberg::Vst::ParamID kGainParam = controls[control_gain_linear].id;
inline constexpr Steinberg::Vst::ParamID kOutputPeakParam = controls[control_output_peak].id;
inline constexpr char kProductId[] = "skellnative.gain.prototype";
inline constexpr const char* kParamId = controls[control_gain_linear].key;
inline constexpr float kDefaultGain = controls[control_gain_linear].initial;
static_assert(controlCount == 2 && control_gain_linear == 0 && control_output_peak == 1);
static_assert(kGainParam == 1000u && kOutputPeakParam == 1001u);
static_assert(kDefaultGain == 0.5f && controls[control_output_peak].initial == 0.f);
static_assert(controls[control_gain_linear].flags == NativeControlFlags::automate
           && controls[control_output_peak].flags == NativeControlFlags::readonly);
static_assert(controls[control_gain_linear].low == 0.f && controls[control_gain_linear].high == 1.f
           && controls[control_gain_linear].skew == 1.f && controls[control_gain_linear].steps == 0);
static_assert(controls[control_output_peak].low == 0.f && controls[control_output_peak].high == 1.f
           && controls[control_output_peak].skew == 1.f && controls[control_output_peak].steps == 0);
} // namespace Skelly::NativeGain
