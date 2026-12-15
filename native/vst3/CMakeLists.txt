cmake_minimum_required(VERSION 3.25)
project(SkellNativeGain VERSION 0.1.0 LANGUAGES C CXX)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "SkellNative direct VST3 prototype targets Windows x64 only")
endif()

option(SKELLNATIVE_BUILD_MINI "Build the Skell Mini Native DEV pilot (local source only)" OFF)
set(SKELLNATIVE_MINI_SOURCE "" CACHE PATH "Authorized local exact Mini source checkout; never fetched")

# Pin the MIT-licensed official Steinberg 3.8.1 SDK with its submodules.
# Existing local SDK source avoids network on subsequent builds.
set(SKELLNATIVE_STEINBERG_SDK "" CACHE PATH "Local complete VST3 SDK checkout")
set(SMTG_ENABLE_VSTGUI_SUPPORT OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VST3_HOSTING_EXAMPLES ON CACHE BOOL "" FORCE) # official validator
set(SMTG_CREATE_PLUGIN_LINK OFF CACHE BOOL "" FORCE)

if(SKELLNATIVE_STEINBERG_SDK)
  if(NOT EXISTS "${SKELLNATIVE_STEINBERG_SDK}/CMakeLists.txt" OR
     NOT EXISTS "${SKELLNATIVE_STEINBERG_SDK}/public.sdk/source/vst/vstaudioeffect.h" OR
     NOT EXISTS "${SKELLNATIVE_STEINBERG_SDK}/pluginterfaces/vst/ivstaudioprocessor.h" OR
     NOT EXISTS "${SKELLNATIVE_STEINBERG_SDK}/base/source/fobject.h" OR
     NOT EXISTS "${SKELLNATIVE_STEINBERG_SDK}/cmake/modules/SMTG_AddVST3Library.cmake")
    message(FATAL_ERROR "SDK path must be a COMPLETE recursive VST3 SDK checkout")
  endif()
  set(SDK_ROOT "${SKELLNATIVE_STEINBERG_SDK}")
  add_subdirectory("${SDK_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/steinberg")
else()
  include(FetchContent)
  FetchContent_Declare(
    skell_steinberg_sdk
    GIT_REPOSITORY https://github.com/steinbergmedia/vst3sdk.git
    GIT_TAG 3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96
    GIT_SHALLOW FALSE
    GIT_SUBMODULES_RECURSE TRUE
  )
  FetchContent_MakeAvailable(skell_steinberg_sdk)
  set(SDK_ROOT "${skell_steinberg_sdk_SOURCE_DIR}")
endif()

add_library(SkellNativeDSP INTERFACE)
target_include_directories(SkellNativeDSP INTERFACE
  "${CMAKE_CURRENT_LIST_DIR}/../include")
target_compile_features(SkellNativeDSP INTERFACE cxx_std_17)

# Shared host-neutral SkellDraw semantic controls + Win32 drawing adapter.
add_library(SkellDrawControls INTERFACE)
target_include_directories(SkellDrawControls INTERFACE
  "${CMAKE_CURRENT_LIST_DIR}/../skelldraw/include")
target_compile_features(SkellDrawControls INTERFACE cxx_std_17)

smtg_add_vst3plugin(SkellNativeGain
  Source/NativeGainProcessor.cpp
  Source/NativeGainController.cpp
  Source/NativeGainFactory.cpp
  Source/NativeGainIDs.h
  Source/NativeGainStateBridge.h
  Source/SkellDrawWin32.h
  Source/SkellDrawWin32.cpp
)
target_compile_features(SkellNativeGain PRIVATE cxx_std_17)
target_include_directories(SkellNativeGain PRIVATE "${CMAKE_CURRENT_LIST_DIR}/Source")
target_link_libraries(SkellNativeGain PRIVATE sdk SkellNativeDSP SkellDrawControls user32 gdi32)

# Independent actual HWND attach, paint, resizing and input smoke.
add_executable(SkellDrawUiSmoke
  tests/SkellDrawUiSmoke.cpp
  Source/SkellDrawWin32.h
  Source/SkellDrawWin32.cpp
)
target_compile_features(SkellDrawUiSmoke PRIVATE cxx_std_17)
# Only profiling smoke pays for high-resolution timers and counter updates.
# The real SkellNativeGain VST3 deliberately omits this definition.
target_compile_definitions(SkellDrawUiSmoke PRIVATE SKELLDRAW_PROFILE=1)
target_include_directories(SkellDrawUiSmoke PRIVATE
  "${CMAKE_CURRENT_LIST_DIR}/Source")
target_link_libraries(SkellDrawUiSmoke PRIVATE sdk SkellDrawControls user32 gdi32)



# Actual VST3 IAudioProcessor adapter (not merely the DSP kernel), compiled
# from the exact same source as the native VST3 binary. Separate executable
# models process data / sample-offset queues / meter outputs in memory.
add_executable(SkellNativeVst3AdapterBench
  tests/SkellNativeVst3AdapterBench.cpp
  Source/NativeGainProcessor.cpp
  Source/NativeGainIDs.h
  Source/NativeGainStateBridge.h
  "${SDK_ROOT}/public.sdk/source/vst/hosting/parameterchanges.cpp"
)
target_compile_features(SkellNativeVst3AdapterBench PRIVATE cxx_std_17)
target_include_directories(SkellNativeVst3AdapterBench PRIVATE
  "${CMAKE_CURRENT_LIST_DIR}/Source")
target_link_libraries(SkellNativeVst3AdapterBench PRIVATE sdk SkellNativeDSP)
if(MSVC)
  target_compile_options(SkellNativeVst3AdapterBench PRIVATE /O2 /W4)
endif()

# Host validator and real FL Studio session tests are separate release gates.

# The upstream Steinberg moduleinfo generator currently emits trailing commas
# that fail strict RFC 8259 JSON parsers. Re-serialize the *generated factory
# metadata* after compilation, not a hand-maintained second class registry.
# Verify IDs and other semantics before writing to avoid hiding bad manifests.
find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
# Gain and Mini share the same pinned compiler and offline override.
include(FetchContent)
set(SKELLNATIVE_SKELLLANG_SOURCE "" CACHE PATH "Local SkellLang compiler checkout override")
if(SKELLNATIVE_SKELLLANG_SOURCE)
  set(FETCHCONTENT_SOURCE_DIR_SKELLLANG_COMPILER "${SKELLNATIVE_SKELLLANG_SOURCE}")
endif()
FetchContent_Declare(skelllang_compiler
  GIT_REPOSITORY https://github.com/skellyruno/skellLang.git
  GIT_TAG 3172f7639cb75ca12dd4ace9ccdd347c62973b3e
  SOURCE_SUBDIR compiler-only)
FetchContent_MakeAvailable(skelllang_compiler)
set(gain_controls "${CMAKE_CURRENT_BINARY_DIR}/GainControls.inc")
add_custom_command(OUTPUT "${gain_controls}"
  COMMAND "${CMAKE_COMMAND}" -E rm -f "${gain_controls}"
  COMMAND "${Python3_EXECUTABLE}" -B -m skelllang.talk
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Gain.talk.skell" "${gain_controls}" --against "${CMAKE_CURRENT_SOURCE_DIR}/Source/Gain.skell"
  WORKING_DIRECTORY "${skelllang_compiler_SOURCE_DIR}"
  DEPENDS Source/Gain.skell Source/Gain.talk.skell "${skelllang_compiler_SOURCE_DIR}/skelllang/talk.py" "${skelllang_compiler_SOURCE_DIR}/skelllang/native_controls.py"
  VERBATIM)
add_custom_target(SkellNativeGainControls DEPENDS "${gain_controls}")
# The legacy compiler refuses overwrites. Remove ONLY our generated build output.
set(spacer_controls "${CMAKE_CURRENT_BINARY_DIR}/SpacerControls.inc")
add_custom_command(OUTPUT "${spacer_controls}"
  COMMAND "${CMAKE_COMMAND}" -E rm -f "${spacer_controls}"
  COMMAND "${Python3_EXECUTABLE}" -B -m skelllang.talk
    "${CMAKE_CURRENT_SOURCE_DIR}/Spacer/Spacer.talk.skell" "${spacer_controls}" --against "${CMAKE_CURRENT_SOURCE_DIR}/Spacer/Spacer.skell"
  WORKING_DIRECTORY "${skelllang_compiler_SOURCE_DIR}"
  DEPENDS Spacer/Spacer.skell Spacer/Spacer.talk.skell "${skelllang_compiler_SOURCE_DIR}/skelllang/talk.py"
    "${skelllang_compiler_SOURCE_DIR}/skelllang/legacy_controls.py"
    "${skelllang_compiler_SOURCE_DIR}/skelllang/native_controls.py"
  VERBATIM)
add_custom_target(SkellNativeSpacerControls DEPENDS "${spacer_controls}")
foreach(target SkellNativeGain SkellNativeVst3AdapterBench)
  add_dependencies(${target} SkellNativeGainControls)
  target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
endforeach()
add_custom_command(TARGET SkellNativeGain POST_BUILD
  COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/../../tools/normalize_moduleinfo.py" "${CMAKE_BINARY_DIR}"
  COMMENT "Ensure Steinberg moduleinfo.json is strict validated JSON"
  VERBATIM
)

option(SKELLNATIVE_BUILD_SPACER "Build the separate Skell Spacer Native DEV pilot" OFF)
set(SKELLNATIVE_SPACER_SOURCE "" CACHE PATH "Pinned Skell Spacer reference checkout")
if(SKELLNATIVE_BUILD_SPACER)
  if(NOT SKELLNATIVE_SPACER_SOURCE)
    include(FetchContent)
    FetchContent_Declare(skell_spacer_reference
      GIT_REPOSITORY https://github.com/skellyruno/skell-spacer-vst.git
      GIT_TAG 05373baa6fb87ed870cb572d1fff888b1747daf7
      SOURCE_SUBDIR native-headers-only)
    FetchContent_MakeAvailable(skell_spacer_reference)
    set(SKELLNATIVE_SPACER_SOURCE "${skell_spacer_reference_SOURCE_DIR}")
  endif()
  foreach(header SpacerDSP.h ZeroLatencyEngine.h)
    if(NOT EXISTS "${SKELLNATIVE_SPACER_SOURCE}/Source/${header}")
      message(FATAL_ERROR "Missing Spacer reference DSP header: ${header}")
    endif()
  endforeach()
  # V16 keeps these header names but removes the Studio DSP. Fail at configure
  # time with an actionable error if a V16 checkout is provided accidentally.
  file(STRINGS "${SKELLNATIVE_SPACER_SOURCE}/Source/SpacerDSP.h"
    SKELLNATIVE_SPACER_STUDIO_DECLARATION REGEX "^class SpacerEngine ")
  if(NOT SKELLNATIVE_SPACER_STUDIO_DECLARATION)
    message(FATAL_ERROR
      "The two-engine Spacer DEV target needs Spacer reference 05373baa. "
      "The supplied checkout has no Studio engine. Omit SKELLNATIVE_SPACER_SOURCE to fetch the pinned source.")
  endif()
  smtg_add_vst3plugin(SkellSpacerNative PACKAGE_NAME "Skell Spacer Native DEV"
    Spacer/Factory.cpp Spacer/VstProcessor.cpp Spacer/VstController.cpp Spacer/Editor.cpp)
  add_dependencies(SkellSpacerNative SkellNativeSpacerControls)
  target_include_directories(SkellSpacerNative PRIVATE "${SKELLNATIVE_SPACER_SOURCE}/Source" "${CMAKE_CURRENT_BINARY_DIR}")
  target_link_libraries(SkellSpacerNative PRIVATE sdk SkellNativeDSP SkellDrawControls user32 gdi32)
  # Steinberg's moduleinfo generator can emit non-RFC JSON trailing commas.
  # Validate exact Spacer factory IDs and write strict JSON before CI bundles.
  add_custom_command(TARGET SkellSpacerNative POST_BUILD
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/../../tools/normalize_moduleinfo.py"
      "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>" --product "Skell Spacer Native DEV"
    COMMENT "Normalize and verify strict Spacer native VST3 module metadata"
    VERBATIM)

endif()

if(SKELLNATIVE_BUILD_SPACER OR SKELLNATIVE_BUILD_MINI)
  add_executable(SpacerVst3Parity tests/SpacerVst3Parity.cpp
    "${SDK_ROOT}/public.sdk/source/common/memorystream.cpp"
    "${SDK_ROOT}/public.sdk/source/vst/hosting/module_win32.cpp"
    "${SDK_ROOT}/public.sdk/source/vst/hosting/plugprovider.cpp")
  add_dependencies(SpacerVst3Parity SkellNativeSpacerControls)
  target_include_directories(SpacerVst3Parity PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
  target_compile_features(SpacerVst3Parity PRIVATE cxx_std_17)
  target_link_libraries(SpacerVst3Parity PRIVATE sdk_hosting user32 gdi32)
endif()
if(SKELLNATIVE_BUILD_MINI)
  if(NOT EXISTS "${SKELLNATIVE_MINI_SOURCE}/dsp/RealtimeTuner.hpp")
    message(FATAL_ERROR "Mini requires an authorized local engine checkout; no private Git clone is performed")
  endif()
  find_package(Git REQUIRED)
  execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${SKELLNATIVE_MINI_SOURCE}" rev-parse HEAD
    OUTPUT_VARIABLE mini_head OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE mini_status)
  if(NOT mini_status EQUAL 0 OR NOT mini_head STREQUAL "6a1c0267967cab696f8d3b3371e9c40a4ed75a78")
    message(FATAL_ERROR "Mini local engine must match the exact reference checkpoint")
  endif()
  set(mini_controls "${CMAKE_CURRENT_BINARY_DIR}/MiniControls.inc")
  add_custom_command(OUTPUT "${mini_controls}"
    COMMAND "${CMAKE_COMMAND}" -E rm -f "${mini_controls}"
    COMMAND "${Python3_EXECUTABLE}" -B -m skelllang.talk
      "${CMAKE_CURRENT_SOURCE_DIR}/Mini/Mini.talk.skell" "${mini_controls}" --against "${CMAKE_CURRENT_SOURCE_DIR}/Mini/Mini.skell"
    WORKING_DIRECTORY "${skelllang_compiler_SOURCE_DIR}"
    DEPENDS Mini/Mini.skell Mini/Mini.talk.skell "${skelllang_compiler_SOURCE_DIR}/skelllang/talk.py" "${skelllang_compiler_SOURCE_DIR}/skelllang/native_controls.py"
    VERBATIM)
  # Keep official validation as a CTest gate. The SDK logs ERROR for deliberately
  # rejected unsupported rates even when its test passes; MSBuild interprets that
  # console text as a compiler error. CTest preserves the full validator output.
  set(saved_run_validator "${SMTG_RUN_VST_VALIDATOR}")
  set(SMTG_RUN_VST_VALIDATOR OFF)
  smtg_add_vst3plugin(SkellMiniNative PACKAGE_NAME "Skell Mini Native DEV"
    Mini/Mini.cpp Mini/MiniEditor.h "${mini_controls}")
  set(SMTG_RUN_VST_VALIDATOR "${saved_run_validator}")
  add_dependencies(SkellMiniNative validator)
  enable_testing()
  add_test(NAME SkellMiniOfficialValidator COMMAND $<TARGET_FILE:validator>
    "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>/Skell Mini Native DEV.vst3")
  add_test(NAME SkellMiniBinaryAudio COMMAND $<TARGET_FILE:SpacerVst3Parity> --mini
    "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>/Skell Mini Native DEV.vst3")
  target_include_directories(SkellMiniNative PRIVATE
    "${SKELLNATIVE_MINI_SOURCE}/dsp" "${CMAKE_CURRENT_BINARY_DIR}")
  target_link_libraries(SkellMiniNative PRIVATE sdk SkellNativeDSP SkellDrawControls user32 gdi32)
  add_custom_command(TARGET SkellMiniNative POST_BUILD
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/../../tools/normalize_moduleinfo.py"
      "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>" --product "Skell Mini Native DEV"
    VERBATIM)

endif()

# Native parameter/state/automation contracts, exercised against real SDK queues.
enable_testing()
add_executable(SkellNativeControlTests tests/ControlRuntimeTests.cpp
  "${SDK_ROOT}/public.sdk/source/common/memorystream.cpp")
target_link_libraries(SkellNativeControlTests PRIVATE sdk_hosting sdk SkellNativeDSP)
target_compile_features(SkellNativeControlTests PRIVATE cxx_std_17)
if(MSVC)
  target_compile_options(SkellNativeControlTests PRIVATE /W4 /WX)
endif()
add_test(NAME SkellNativeControlTests COMMAND SkellNativeControlTests)
add_executable(SkellNativeLegacySpacerControls tests/LegacySpacerControls.cpp)
add_dependencies(SkellNativeLegacySpacerControls SkellNativeSpacerControls)
target_include_directories(SkellNativeLegacySpacerControls PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_features(SkellNativeLegacySpacerControls PRIVATE cxx_std_17)
add_test(NAME SkellNativeLegacySpacerControls COMMAND SkellNativeLegacySpacerControls)
# The existing CI target also builds the new parity executable before CTest.
add_dependencies(SkellNativeControlTests SkellNativeLegacySpacerControls)

# Headless DEV pilot. This never replaces the released Snap class identity.
option(SKELLNATIVE_BUILD_SNAP "Build experimental headless Snap native VST3" OFF)
set(SKELLNATIVE_SNAP_SOURCE "" CACHE PATH "Local pinned Snap archive checkout")
if(SKELLNATIVE_BUILD_SNAP)
  if(NOT SKELLNATIVE_SNAP_SOURCE)
    FetchContent_Declare(skellsnap_reference
      GIT_REPOSITORY https://github.com/skellyruno/skell-snap.git
      GIT_TAG 8a4876259ebf30dd100204be1cf9beae2c3b5f03
      SOURCE_SUBDIR archive-only)
    FetchContent_MakeAvailable(skellsnap_reference)
    set(SKELLNATIVE_SNAP_SOURCE "${skellsnap_reference_SOURCE_DIR}")
  endif()
  set(snap_core "${CMAKE_CURRENT_BINARY_DIR}/SnapCore.h")
  set(snap_controls "${CMAKE_CURRENT_BINARY_DIR}/SnapControls.inc")
  add_custom_command(OUTPUT "${snap_core}"
    COMMAND "${CMAKE_COMMAND}" -E rm -f "${snap_core}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/recover_snap_core.py"
      "${SKELLNATIVE_SNAP_SOURCE}" "${snap_core}" --variant baseline
    DEPENDS ../../tools/recover_snap_core.py VERBATIM)
  add_custom_command(OUTPUT "${snap_controls}"
    COMMAND "${CMAKE_COMMAND}" -E rm -f "${snap_controls}"
    COMMAND "${Python3_EXECUTABLE}" -B -m skelllang.talk
      "${CMAKE_CURRENT_SOURCE_DIR}/Snap/Snap.talk.skell" "${snap_controls}"
    WORKING_DIRECTORY "${skelllang_compiler_SOURCE_DIR}"
    DEPENDS Snap/Snap.talk.skell "${skelllang_compiler_SOURCE_DIR}/skelllang/talk.py"
      "${skelllang_compiler_SOURCE_DIR}/skelllang/native_controls.py" VERBATIM)
  add_custom_target(SkellSnapGenerated DEPENDS "${snap_core}" "${snap_controls}")
  set(saved_run_validator "${SMTG_RUN_VST_VALIDATOR}")
  set(SMTG_RUN_VST_VALIDATOR OFF)
  smtg_add_vst3plugin(SkellSnapNative PACKAGE_NAME "Skell Snap Native DEV" Snap/Snap.cpp)
  set(SMTG_RUN_VST_VALIDATOR "${saved_run_validator}")
  add_dependencies(SkellSnapNative SkellSnapGenerated validator)
  target_include_directories(SkellSnapNative PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
  target_link_libraries(SkellSnapNative PRIVATE sdk SkellNativeDSP)
  target_compile_features(SkellSnapNative PRIVATE cxx_std_17)
  add_custom_command(TARGET SkellSnapNative POST_BUILD
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/../../tools/normalize_moduleinfo.py"
      "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>" --product "Skell Snap Native DEV" VERBATIM)
  add_executable(SkellSnapNativeContracts ../tests/SnapControlTests.cpp)
  add_dependencies(SkellSnapNativeContracts SkellSnapGenerated)
  target_include_directories(SkellSnapNativeContracts PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
  target_link_libraries(SkellSnapNativeContracts PRIVATE SkellNativeDSP)
  add_test(NAME SkellSnapNativeContracts COMMAND SkellSnapNativeContracts)
  add_test(NAME SkellSnapOfficialValidator COMMAND $<TARGET_FILE:validator>
    "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>/Skell Snap Native DEV.vst3")
endif()

# Build the complete public test set through a single dependency graph.
# Preserve every existing target, validator and test; do not change full builds.
if(TARGET SkellNativeGain AND TARGET SkellSpacerNative AND TARGET SkellSnapNative
   AND TARGET SkellNativeControlTests AND TARGET SkellNativeVst3AdapterBench
   AND TARGET SpacerVst3Parity AND TARGET SkellSnapNativeContracts AND TARGET validator)
  add_custom_target(SkellPublicVst3Build)
  add_dependencies(SkellPublicVst3Build
    SkellNativeGain SkellSpacerNative SkellSnapNative SkellNativeControlTests
    SkellNativeVst3AdapterBench SpacerVst3Parity SkellSnapNativeContracts validator)
endif()

# Third, separate hybrid language variants: generated arithmetic + existing host.
set(SKELLNATIVE_PORT_LANG_SOURCE "" CACHE PATH "Pinned SkellLang ordered-kernel compiler checkout")
if(SKELLNATIVE_PORT_LANG_SOURCE)
  if(NOT SKELLNATIVE_BUILD_SPACER OR NOT SKELLNATIVE_BUILD_SNAP)
    message(FATAL_ERROR "Language ports require both pinned public reference checkouts")
  endif()
  get_filename_component(SKELL_PORT_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
  include("${SKELL_PORT_REPO_ROOT}/cmake/SkellLanguagePorts.cmake")
  skell_language_ports(SkellLanguagePortsGenerated "${SKELLNATIVE_PORT_LANG_SOURCE}" "${SKELLNATIVE_SPACER_SOURCE}" "${SKELLNATIVE_SNAP_SOURCE}")
  set(saved_run_validator "${SMTG_RUN_VST_VALIDATOR}")
  set(SMTG_RUN_VST_VALIDATOR OFF)
  smtg_add_vst3plugin(SkellSpacerLang PACKAGE_NAME "Skell Spacer Lang DEV"
    Spacer/Factory.cpp Spacer/VstProcessor.cpp Spacer/VstController.cpp Spacer/Editor.cpp)
  smtg_add_vst3plugin(SkellSnapLang PACKAGE_NAME "Skell Snap Lang DEV" Snap/Snap.cpp)
  set(SMTG_RUN_VST_VALIDATOR "${saved_run_validator}")
  target_compile_definitions(SkellSpacerLang PRIVATE SKELLNATIVE_SPACER_LANG=1)
  target_compile_definitions(SkellSnapLang PRIVATE SKELLNATIVE_SNAP_LANG=1)
  add_dependencies(SkellSpacerLang SkellLanguagePortsGenerated SkellNativeSpacerControls validator)
  add_dependencies(SkellSnapLang SkellLanguagePortsGenerated SkellSnapGenerated validator)
  target_include_directories(SkellSpacerLang PRIVATE "${SKELL_LANGUAGE_PORT_DIR}" "${SKELLNATIVE_SPACER_SOURCE}/Source" "${CMAKE_CURRENT_BINARY_DIR}")
  target_include_directories(SkellSnapLang PRIVATE "${SKELL_LANGUAGE_PORT_DIR}" "${CMAKE_CURRENT_BINARY_DIR}")
  target_link_libraries(SkellSpacerLang PRIVATE sdk SkellNativeDSP SkellDrawControls user32 gdi32)
  target_link_libraries(SkellSnapLang PRIVATE sdk SkellNativeDSP)
  foreach(target SkellSpacerLang SkellSnapLang)
    target_compile_features(${target} PRIVATE cxx_std_17)
    if(MSVC)
      target_compile_options(${target} PRIVATE /fp:strict)
    endif()
  endforeach()
  foreach(target SkellSpacerLang SkellSnapLang)
    if(target STREQUAL "SkellSpacerLang")
      set(product "Skell Spacer Lang DEV")
    else()
      set(product "Skell Snap Lang DEV")
    endif()
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND "${Python3_EXECUTABLE}" "${SKELL_PORT_REPO_ROOT}/tools/normalize_moduleinfo.py"
        "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>" --product "${product}" VERBATIM)
    add_test(NAME ${target}OfficialValidator COMMAND $<TARGET_FILE:validator> "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>/${product}.vst3")
  endforeach()
  add_dependencies(SkellPublicVst3Build SkellSpacerLang SkellSnapLang)
endif()

include("${CMAKE_CURRENT_LIST_DIR}/ForgePilot/Pilot.cmake")

include("${CMAKE_CURRENT_LIST_DIR}/ForgeInteractive/Interactive.cmake")

include("${CMAKE_CURRENT_LIST_DIR}/ForgeInteractive/Parallel.cmake")

include("${CMAKE_CURRENT_LIST_DIR}/ForgeInteractive/Hybrid.cmake")

include("${CMAKE_CURRENT_LIST_DIR}/ForgeInteractive/Live.cmake")

include("${CMAKE_CURRENT_LIST_DIR}/ForgeInteractive/Generic.cmake")

include("${CMAKE_CURRENT_LIST_DIR}/ForgeInstant/Instant.cmake")
