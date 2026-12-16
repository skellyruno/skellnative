cmake_minimum_required(VERSION 3.16)
project(SkellNativeDSP VERSION 0.1 LANGUAGES CXX)

# JUCE-free C++17 DSP foundation. No plugin SDK or GUI dependencies.
add_library(SkellNativeDSP INTERFACE)
target_include_directories(SkellNativeDSP INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_compile_features(SkellNativeDSP INTERFACE cxx_std_17)

option(SKELLNATIVE_BUILD_TESTS "Build JUCE-free regression tests" ON)
if(SKELLNATIVE_BUILD_TESTS)
  enable_testing()
  add_executable(SkellNativeDspTests tests/test_native_dsp.cpp)
  target_link_libraries(SkellNativeDspTests PRIVATE SkellNativeDSP)
  target_compile_features(SkellNativeDspTests PRIVATE cxx_std_17)
  if(MSVC)
    target_compile_options(SkellNativeDspTests PRIVATE /W4 /WX)
  else()
    target_compile_options(SkellNativeDspTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
  endif()
  add_test(NAME SkellNativeDspTests COMMAND SkellNativeDspTests)

  # Custom editor resource qualification is independent of the DSP and SDK.
  add_executable(SkellNativeVisualLayoutTests tests/visual_layout_contract_tests.cpp)
  target_include_directories(SkellNativeVisualLayoutTests PRIVATE vst3/ForgeInstant)
  target_compile_features(SkellNativeVisualLayoutTests PRIVATE cxx_std_17)
  if(MSVC)
    target_compile_options(SkellNativeVisualLayoutTests PRIVATE /W4 /WX)
  else()
    target_compile_options(SkellNativeVisualLayoutTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
  endif()
  add_test(NAME SkellNativeVisualLayoutTests COMMAND SkellNativeVisualLayoutTests)

  add_executable(SkellNativeAudioBufferTests tests/audio_buffer_contract_tests.cpp)
  target_include_directories(SkellNativeAudioBufferTests PRIVATE vst3/ForgeInteractive)
  target_compile_features(SkellNativeAudioBufferTests PRIVATE cxx_std_17)
  if(MSVC)
    target_compile_options(SkellNativeAudioBufferTests PRIVATE /W4 /WX)
  else()
    target_compile_options(SkellNativeAudioBufferTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
  endif()
  add_test(NAME SkellNativeAudioBufferTests COMMAND SkellNativeAudioBufferTests)

  # Compile the same numerical tests with SIMD explicitly disabled.
  # This guards the scalar fallback for ARM/older x86 and provides a
  # compile-time reference to the portable finite-sanitization semantics.
  add_executable(SkellNativeDspScalarTests tests/test_native_dsp.cpp)
  target_link_libraries(SkellNativeDspScalarTests PRIVATE SkellNativeDSP)
  target_compile_features(SkellNativeDspScalarTests PRIVATE cxx_std_17)
  target_compile_definitions(SkellNativeDspScalarTests PRIVATE
    SKELLNATIVE_DISABLE_SIMD=1)
  if(MSVC)
    target_compile_options(SkellNativeDspScalarTests PRIVATE /W4 /WX)
  else()
    target_compile_options(SkellNativeDspScalarTests PRIVATE
      -Wall -Wextra -Wpedantic -Werror)
  endif()
  add_test(NAME SkellNativeDspScalarTests COMMAND SkellNativeDspScalarTests)
endif()

# Benchmarks are opt-in and must never gate audio correctness by timing.
option(SKELLNATIVE_BUILD_BENCHMARKS "Build optional portable DSP timing smoke" OFF)
if(SKELLNATIVE_BUILD_BENCHMARKS)
  enable_testing()
  add_executable(SkellNativeBenchmark benchmarks/benchmark_dsp.cpp)
  target_link_libraries(SkellNativeBenchmark PRIVATE SkellNativeDSP)
  target_compile_features(SkellNativeBenchmark PRIVATE cxx_std_17)
  if(MSVC)
    target_compile_options(SkellNativeBenchmark PRIVATE /O2 /W4 /WX)
  else()
    target_compile_options(SkellNativeBenchmark PRIVATE -O3 -Wall -Wextra -Wpedantic -Werror)
  endif()
  add_test(NAME SkellNativeBenchmarkSmoke COMMAND SkellNativeBenchmark)
endif()

# UI semantics compile independently of a plugin host and of Windows.
add_library(SkellDrawComponents INTERFACE)
target_include_directories(SkellDrawComponents INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/skelldraw/include>)
target_compile_features(SkellDrawComponents INTERFACE cxx_std_17)

if(SKELLNATIVE_BUILD_TESTS)
  add_executable(SkellDrawComponentsTests skelldraw/tests/test_components.cpp)
  target_link_libraries(SkellDrawComponentsTests PRIVATE SkellDrawComponents)
  if(MSVC)
    target_compile_options(SkellDrawComponentsTests PRIVATE /W4 /WX)
  else()
    target_compile_options(SkellDrawComponentsTests PRIVATE -Wall -Wextra -Wpedantic -Werror)
  endif()
  add_test(NAME SkellDrawComponentsTests COMMAND SkellDrawComponentsTests)
endif()

# Opt-in catalog DSP migration gates. Local callers supply existing verified
# checkouts; the ordinary offline foundation build needs no new dependencies.
set(SKELLNATIVE_SNAP_SOURCE "" CACHE PATH "Pinned Snap archive checkout")
set(SKELLNATIVE_SMILE_SOURCE "" CACHE PATH "Pinned Smile reference checkout")
set(SKELLNATIVE_CATALOG_LANG_SOURCE "" CACHE PATH "Pinned SkellLang checkout")
if(SKELLNATIVE_BUILD_TESTS AND (SKELLNATIVE_SNAP_SOURCE OR SKELLNATIVE_SMILE_SOURCE OR SKELLNATIVE_CATALOG_LANG_SOURCE))
  find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
  if(SKELLNATIVE_CATALOG_LANG_SOURCE)
    set(spacer_controls "${CMAKE_CURRENT_BINARY_DIR}/SpacerControls.inc")
    add_custom_command(OUTPUT "${spacer_controls}"
      COMMAND "${CMAKE_COMMAND}" -E rm -f "${spacer_controls}"
      COMMAND "${Python3_EXECUTABLE}" -B -m skelllang.talk
        "${CMAKE_CURRENT_SOURCE_DIR}/vst3/Spacer/Spacer.talk.skell" "${spacer_controls}" --against "${CMAKE_CURRENT_SOURCE_DIR}/vst3/Spacer/Spacer.skell"
      WORKING_DIRECTORY "${SKELLNATIVE_CATALOG_LANG_SOURCE}"
      DEPENDS vst3/Spacer/Spacer.skell vst3/Spacer/Spacer.talk.skell
        "${SKELLNATIVE_CATALOG_LANG_SOURCE}/skelllang/talk.py"
        "${SKELLNATIVE_CATALOG_LANG_SOURCE}/skelllang/legacy_controls.py"
        "${SKELLNATIVE_CATALOG_LANG_SOURCE}/skelllang/native_controls.py" VERBATIM)
    add_executable(SkellCatalogSpacerContracts vst3/tests/LegacySpacerControls.cpp "${spacer_controls}")
    target_include_directories(SkellCatalogSpacerContracts PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_compile_features(SkellCatalogSpacerContracts PRIVATE cxx_std_17)
    add_test(NAME SkellCatalogSpacerContracts COMMAND SkellCatalogSpacerContracts)
    add_test(NAME SkellCatalogSmileDeclaration COMMAND "${Python3_EXECUTABLE}" -B -m skelllang.talk
      "${CMAKE_CURRENT_SOURCE_DIR}/vst3/migration/Smile.talk.skell" --check --against "${CMAKE_CURRENT_SOURCE_DIR}/vst3/migration/Smile.skell")
    set_tests_properties(SkellCatalogSmileDeclaration PROPERTIES WORKING_DIRECTORY "${SKELLNATIVE_CATALOG_LANG_SOURCE}")
    add_test(NAME SkellCatalogTalkParity COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_talk_parity.py" "${SKELLNATIVE_CATALOG_LANG_SOURCE}" "${CMAKE_CURRENT_SOURCE_DIR}/vst3")
  endif()
  if(SKELLNATIVE_SNAP_SOURCE)
    foreach(variant baseline audition)
      set(core_dir "${CMAKE_CURRENT_BINARY_DIR}/snap-${variant}")
      set(core "${core_dir}/SnapCore.h")
      add_custom_command(OUTPUT "${core}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${core_dir}"
        COMMAND "${CMAKE_COMMAND}" -E rm -f "${core}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/recover_snap_core.py"
          "${SKELLNATIVE_SNAP_SOURCE}" "${core}" --variant "${variant}"
        DEPENDS ../tools/recover_snap_core.py
          "${SKELLNATIVE_SNAP_SOURCE}/audition/skell-snap-dsp-only.patch" VERBATIM)
      add_executable(SkellSnapPilot_${variant} tests/SnapPilotTests.cpp "${core}")
      target_include_directories(SkellSnapPilot_${variant} PRIVATE "${core_dir}")
      target_link_libraries(SkellSnapPilot_${variant} PRIVATE SkellNativeDSP)
      add_test(NAME SkellSnapPilot_${variant} COMMAND SkellSnapPilot_${variant})
    endforeach()
  endif()
  if(SKELLNATIVE_SMILE_SOURCE)
    set(smile_reference "${CMAKE_CURRENT_BINARY_DIR}/SmileReference.h")
    add_custom_command(OUTPUT "${smile_reference}"
      COMMAND "${CMAKE_COMMAND}" -E rm -f "${smile_reference}"
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/recover_smile_reference.py"
        "${SKELLNATIVE_SMILE_SOURCE}" "${smile_reference}"
      DEPENDS ../tools/recover_smile_reference.py
        "${SKELLNATIVE_SMILE_SOURCE}/Source/PluginProcessor.h"
        "${SKELLNATIVE_SMILE_SOURCE}/Source/PluginProcessor.cpp" VERBATIM)
    add_executable(SkellSmilePilotTests tests/SmilePilotTests.cpp "${smile_reference}")
    target_include_directories(SkellSmilePilotTests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(SkellSmilePilotTests PRIVATE SkellNativeDSP)
    add_test(NAME SkellSmilePilotTests COMMAND SkellSmilePilotTests)
  endif()
endif()

# Metadata-only cross-ecosystem contract. Ordinary native builds remain offline,
# JUCE-free and independent of the optional lore/rune source checkout.
set(SKELLNATIVE_RELIC_CORE_SOURCE "" CACHE PATH "Pinned SkellCore relic catalog checkout")
if(SKELLNATIVE_BUILD_TESTS AND SKELLNATIVE_RELIC_CORE_SOURCE)
  if(NOT SKELLNATIVE_CATALOG_LANG_SOURCE)
    message(FATAL_ERROR "Relic verification requires the pinned language source")
  endif()
  if(NOT EXISTS "${SKELLNATIVE_RELIC_CORE_SOURCE}/SkellCore/include/SkellCore/RelicIdentity.h")
    message(FATAL_ERROR "Relic verification requires the exact SkellCore header checkout")
  endif()
  find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
  add_executable(SkellNativeRelicContracts tests/RelicContracts.cpp)
  target_link_libraries(SkellNativeRelicContracts PRIVATE SkellNativeDSP)
  target_include_directories(SkellNativeRelicContracts PRIVATE
    "${SKELLNATIVE_RELIC_CORE_SOURCE}/SkellCore/include")
  if(MSVC)
    target_compile_options(SkellNativeRelicContracts PRIVATE /W4 /WX)
  else()
    target_compile_options(SkellNativeRelicContracts PRIVATE -Wall -Wextra -Wpedantic -Werror)
  endif()
  add_test(NAME SkellNativeRelicContracts COMMAND SkellNativeRelicContracts)
  add_test(NAME SkellNativeRelicSnapshot COMMAND "${Python3_EXECUTABLE}"
    "${SKELLNATIVE_RELIC_CORE_SOURCE}/SkellCore/tools/generate_relic_registry.py"
    --check --against "${SKELLNATIVE_CATALOG_LANG_SOURCE}/skelllang/data/skellenese_canon.json")
endif()

# Opt-in generated-language DSP pilot; never changes shipping SIMD or plugin ABI.
set(SKELLNATIVE_RUNE_SOURCE "" CACHE PATH "Pinned Rune 2 compiler checkout")
if(SKELLNATIVE_BUILD_TESTS AND SKELLNATIVE_RUNE_SOURCE)
  find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
  set(rune_gain "${CMAKE_CURRENT_BINARY_DIR}/NativeRuneGain.hpp")
  set(rune_vector "${CMAKE_CURRENT_BINARY_DIR}/NativeRuneVector.hpp")
  set(rune_audio "${CMAKE_CURRENT_BINARY_DIR}/NativeRuneAudio.hpp")
  add_custom_command(OUTPUT "${rune_audio}"
    COMMAND "${CMAKE_COMMAND}" -E rm -f "${rune_audio}"
    COMMAND "${Python3_EXECUTABLE}" -B -m skelllang.rune
      "${CMAKE_CURRENT_SOURCE_DIR}/migration/NativeGainBlock.rune.skell" "${rune_audio}" --target audio-f32
    WORKING_DIRECTORY "${SKELLNATIVE_RUNE_SOURCE}"
    DEPENDS migration/NativeGainBlock.rune.skell
      "${SKELLNATIVE_RUNE_SOURCE}/skelllang/rune.py"
      "${SKELLNATIVE_RUNE_SOURCE}/skelllang/rune_audio.py"
      "${SKELLNATIVE_RUNE_SOURCE}/skelllang/rune_ir.py"
      "${SKELLNATIVE_RUNE_SOURCE}/skelllang/typed_ir.py" VERBATIM)
  add_custom_command(OUTPUT "${rune_vector}"
    COMMAND "${CMAKE_COMMAND}" -E rm -f "${rune_vector}"
    COMMAND "${Python3_EXECUTABLE}" -B -m skelllang.rune
      "${SKELLNATIVE_RUNE_SOURCE}/examples/RuneVector.skell" "${rune_vector}" --target vector
    WORKING_DIRECTORY "${SKELLNATIVE_RUNE_SOURCE}"
    DEPENDS "${SKELLNATIVE_RUNE_SOURCE}/examples/RuneVector.skell" "${SKELLNATIVE_RUNE_SOURCE}/skelllang/typed_ir.py"
      "${SKELLNATIVE_RUNE_SOURCE}/skelllang/rune.py"
      "${SKELLNATIVE_RUNE_SOURCE}/skelllang/rune_ir.py"
      "${SKELLNATIVE_RUNE_SOURCE}/skelllang/rune_vector.py" VERBATIM)
  add_custom_command(OUTPUT "${rune_gain}"
    COMMAND "${CMAKE_COMMAND}" -E rm -f "${rune_gain}"
    COMMAND "${Python3_EXECUTABLE}" -B -m skelllang.rune
      "${CMAKE_CURRENT_SOURCE_DIR}/migration/NativeGain.rune.skell" "${rune_gain}" --target realtime
    WORKING_DIRECTORY "${SKELLNATIVE_RUNE_SOURCE}"
    DEPENDS migration/NativeGain.rune.skell "${SKELLNATIVE_RUNE_SOURCE}/skelllang/typed_ir.py"
      "${SKELLNATIVE_RUNE_SOURCE}/skelllang/rune.py"
      "${SKELLNATIVE_RUNE_SOURCE}/skelllang/rune_parser.py"
      "${SKELLNATIVE_RUNE_SOURCE}/skelllang/rune_ir.py"
      "${SKELLNATIVE_RUNE_SOURCE}/skelllang/rune_realtime.py" VERBATIM)
  add_executable(SkellNativeRunePilotTests tests/RunePilotTests.cpp "${rune_gain}" "${rune_vector}" "${rune_audio}")
  target_link_libraries(SkellNativeRunePilotTests PRIVATE SkellNativeDSP)
  target_include_directories(SkellNativeRunePilotTests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
  if(MSVC)
    target_compile_options(SkellNativeRunePilotTests PRIVATE /W4 /WX /EHs-c-)
  else()
    target_compile_options(SkellNativeRunePilotTests PRIVATE -Wall -Wextra -Wpedantic -Werror -fno-exceptions -fno-fast-math)
  endif()
  add_test(NAME SkellNativeRunePilotTests COMMAND SkellNativeRunePilotTests)
  add_executable(SkellNativeRunePilotScalarTests tests/RunePilotTests.cpp "${rune_gain}" "${rune_vector}" "${rune_audio}")
  add_dependencies(SkellNativeRunePilotScalarTests SkellNativeRunePilotTests)
  target_link_libraries(SkellNativeRunePilotScalarTests PRIVATE SkellNativeDSP)
  target_include_directories(SkellNativeRunePilotScalarTests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
  target_compile_definitions(SkellNativeRunePilotScalarTests PRIVATE SKELLNATIVE_DISABLE_SIMD=1 SKELLY_RUNE_SCALAR=1)
  if(MSVC)
    target_compile_options(SkellNativeRunePilotScalarTests PRIVATE /W4 /WX /EHs-c-)
  else()
    target_compile_options(SkellNativeRunePilotScalarTests PRIVATE -Wall -Wextra -Wpedantic -Werror -fno-exceptions -fno-fast-math)
  endif()
  add_test(NAME SkellNativeRunePilotScalarTests COMMAND SkellNativeRunePilotScalarTests)
endif()

# Existing host-independent Snap control mapping also runs on Linux.
if(SKELLNATIVE_BUILD_TESTS AND SKELLNATIVE_SNAP_SOURCE AND SKELLNATIVE_CATALOG_LANG_SOURCE)
  set(snap_controls_dir "${CMAKE_CURRENT_BINARY_DIR}/snap-portable-controls")
  set(snap_controls "${snap_controls_dir}/SnapControls.inc")
  add_custom_command(OUTPUT "${snap_controls}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${snap_controls_dir}"
    COMMAND "${CMAKE_COMMAND}" -E rm -f "${snap_controls}"
    COMMAND "${Python3_EXECUTABLE}" -B -m skelllang.talk
      "${CMAKE_CURRENT_SOURCE_DIR}/vst3/Snap/Snap.talk.skell" "${snap_controls}"
    WORKING_DIRECTORY "${SKELLNATIVE_CATALOG_LANG_SOURCE}"
    DEPENDS vst3/Snap/Snap.talk.skell
      "${SKELLNATIVE_CATALOG_LANG_SOURCE}/skelllang/talk.py" VERBATIM)
  add_executable(SkellSnapPortableControls tests/SnapControlTests.cpp "${snap_controls}" "${CMAKE_CURRENT_BINARY_DIR}/snap-baseline/SnapCore.h")
  add_dependencies(SkellSnapPortableControls SkellSnapPilot_baseline)
  target_include_directories(SkellSnapPortableControls PRIVATE "${snap_controls_dir}" "${CMAKE_CURRENT_BINARY_DIR}/snap-baseline")
  target_link_libraries(SkellSnapPortableControls PRIVATE SkellNativeDSP)
  add_test(NAME SkellSnapPortableControls COMMAND SkellSnapPortableControls)
endif()
if(SKELLNATIVE_BUILD_TESTS AND SKELLNATIVE_SMILE_SOURCE AND SKELLNATIVE_CATALOG_LANG_SOURCE)
  add_test(NAME SkellSmileReferenceControls COMMAND "${Python3_EXECUTABLE}" -B
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_smile_reference_controls.py"
    "${SKELLNATIVE_SMILE_SOURCE}" "${CMAKE_CURRENT_SOURCE_DIR}/vst3/migration/Smile.talk.skell")
endif()

# Stateful compiler output is a separate experimental DSP test, not a new plugin.
if(SKELLNATIVE_BUILD_TESTS AND SKELLNATIVE_RUNE_SOURCE)
  set(signal2 "${CMAKE_CURRENT_BINARY_DIR}/NativeEcho2.hpp")
  add_custom_command(OUTPUT "${signal2}"
    COMMAND "${CMAKE_COMMAND}" -E rm -f "${signal2}"
    COMMAND "${Python3_EXECUTABLE}" -B -m skelllang.signal2
      "${SKELLNATIVE_RUNE_SOURCE}/examples/Echo2.signal.skell"
      "${SKELLNATIVE_RUNE_SOURCE}/examples/Echo2.controls.skell" "${signal2}"
    WORKING_DIRECTORY "${SKELLNATIVE_RUNE_SOURCE}"
    DEPENDS "${SKELLNATIVE_RUNE_SOURCE}/skelllang/signal2.py"
      "${SKELLNATIVE_RUNE_SOURCE}/skelllang/talk.py"
      "${SKELLNATIVE_RUNE_SOURCE}/skelllang/native_controls.py"
      "${SKELLNATIVE_RUNE_SOURCE}/examples/Echo2.signal.skell"
      "${SKELLNATIVE_RUNE_SOURCE}/examples/Echo2.controls.skell" VERBATIM)
  add_executable(SkellNativeSignal2Tests tests/Signal2PilotTests.cpp "${signal2}")
  target_include_directories(SkellNativeSignal2Tests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
  target_link_libraries(SkellNativeSignal2Tests PRIVATE SkellNativeDSP)
  if(MSVC)
    target_compile_options(SkellNativeSignal2Tests PRIVATE /W4 /WX /fp:strict)
  else()
    target_compile_options(SkellNativeSignal2Tests PRIVATE -Wall -Wextra -Wpedantic -Werror -fno-exceptions -fno-fast-math -ffp-contract=off)
  endif()
  add_test(NAME SkellNativeSignal2Tests COMMAND SkellNativeSignal2Tests)
  add_executable(SkellNativeRuneBenchmark tests/RuneBenchmark.cpp "${rune_gain}" "${rune_vector}" "${rune_audio}")
  add_dependencies(SkellNativeRuneBenchmark SkellNativeRunePilotTests)
  target_include_directories(SkellNativeRuneBenchmark PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
  target_link_libraries(SkellNativeRuneBenchmark PRIVATE SkellNativeDSP)
  add_test(NAME SkellNativeRuneBenchmark COMMAND SkellNativeRuneBenchmark)
endif()
if(SKELLNATIVE_BUILD_TESTS AND SKELLNATIVE_CATALOG_LANG_SOURCE)
  set(smile_controls "${CMAKE_CURRENT_BINARY_DIR}/SmileControls.inc")
  add_custom_command(OUTPUT "${smile_controls}"
    COMMAND "${CMAKE_COMMAND}" -E rm -f "${smile_controls}"
    COMMAND "${Python3_EXECUTABLE}" -B -m skelllang.talk
      "${CMAKE_CURRENT_SOURCE_DIR}/vst3/migration/Smile.talk.skell" "${smile_controls}"
      --against "${CMAKE_CURRENT_SOURCE_DIR}/vst3/migration/Smile.skell"
    WORKING_DIRECTORY "${SKELLNATIVE_CATALOG_LANG_SOURCE}"
    DEPENDS vst3/migration/Smile.talk.skell vst3/migration/Smile.skell
      "${SKELLNATIVE_CATALOG_LANG_SOURCE}/skelllang/talk.py" VERBATIM)
  add_executable(SkellSmilePortableControls tests/SmileControlTests.cpp "${smile_controls}")
  target_include_directories(SkellSmilePortableControls PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
  target_link_libraries(SkellSmilePortableControls PRIVATE SkellNativeDSP)
  add_test(NAME SkellSmilePortableControls COMMAND SkellSmilePortableControls)
endif()

# Magic is an opt-in generated multi-operation f32 experiment.
if(SKELLNATIVE_BUILD_TESTS AND SKELLNATIVE_RUNE_SOURCE)
  set(magic_header "${CMAKE_CURRENT_BINARY_DIR}/NativeMagic.hpp")
  add_custom_command(OUTPUT "${magic_header}"
    COMMAND "${CMAKE_COMMAND}" -E rm -f "${magic_header}"
    COMMAND "${Python3_EXECUTABLE}" -B -m skelllang.rune
      "${CMAKE_CURRENT_SOURCE_DIR}/migration/NativeMagic.rune.skell" "${magic_header}" --target magic-f32
    WORKING_DIRECTORY "${SKELLNATIVE_RUNE_SOURCE}"
    DEPENDS migration/NativeMagic.rune.skell
      "${SKELLNATIVE_RUNE_SOURCE}/skelllang/rune.py"
      "${SKELLNATIVE_RUNE_SOURCE}/skelllang/rune_ir.py"
      "${SKELLNATIVE_RUNE_SOURCE}/skelllang/rune_parser.py"
      "${SKELLNATIVE_RUNE_SOURCE}/skelllang/typed_ir.py"
      "${SKELLNATIVE_RUNE_SOURCE}/skelllang/kult.py"
      "${SKELLNATIVE_RUNE_SOURCE}/skelllang/rune_magic.py" VERBATIM)
  foreach(target SkellNativeMagicTests SkellNativeMagicScalarTests)
    add_executable(${target} tests/MagicPilotTests.cpp "${magic_header}")
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(${target} PRIVATE SkellNativeDSP)
    if(MSVC)
      target_compile_options(${target} PRIVATE /W4 /WX /fp:strict)
    else()
      target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror -fno-exceptions -fno-fast-math -ffp-contract=off)
    endif()
    add_test(NAME ${target} COMMAND ${target})
  endforeach()
  add_dependencies(SkellNativeMagicScalarTests SkellNativeMagicTests)
  target_compile_definitions(SkellNativeMagicScalarTests PRIVATE SKELLY_RUNE_SCALAR=1 SKELLNATIVE_DISABLE_SIMD=1)
endif()

# Runtime ISA selection is tested in a separate optional executable. Production
# plugins continue to use their pinned, existing DSP and compiler contracts.
if(SKELLNATIVE_BUILD_TESTS AND SKELLNATIVE_RUNE_SOURCE)
  include("${SKELLNATIVE_RUNE_SOURCE}/cmake/SkellMagicDispatch.cmake")
  skell_magic_library(SkellNativeMagicAuto "${SKELLNATIVE_RUNE_SOURCE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/migration/NativeMagic.rune.skell")
  add_executable(SkellNativeMagicDispatchTests tests/MagicPilotTests.cpp)
  target_compile_definitions(SkellNativeMagicDispatchTests PRIVATE SKELLNATIVE_MAGIC_RUNTIME=1)
  target_link_libraries(SkellNativeMagicDispatchTests PRIVATE SkellNativeDSP SkellNativeMagicAuto)
  if(MSVC)
    target_compile_options(SkellNativeMagicDispatchTests PRIVATE /W4 /WX /fp:strict)
  else()
    target_compile_options(SkellNativeMagicDispatchTests PRIVATE -Wall -Wextra -Wpedantic -Werror -fno-exceptions -fno-fast-math -ffp-contract=off)
  endif()
  add_test(NAME SkellNativeMagicDispatchTests COMMAND SkellNativeMagicDispatchTests)
endif()

# Prepared Magic: keep baseline and scalar variants isolated; no global ISA flags.
if(SKELLNATIVE_BUILD_TESTS AND SKELLNATIVE_RUNE_SOURCE)
  foreach(target SkellNativeMagicPreparedTests SkellNativeMagicPreparedScalarTests)
    add_executable(${target} tests/MagicPilotTests.cpp "${magic_header}")
    add_dependencies(${target} SkellNativeMagicTests)
    target_compile_definitions(${target} PRIVATE SKELLNATIVE_MAGIC_PREPARED=1)
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(${target} PRIVATE SkellNativeDSP)
    if(MSVC)
      target_compile_options(${target} PRIVATE /W4 /WX /fp:strict)
    else()
      target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror -fno-exceptions -fno-fast-math -ffp-contract=off)
      if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|x86_64|i.86|x86)$")
        target_compile_options(${target} PRIVATE -mno-avx -mno-avx2)
      endif()
    endif()
    add_test(NAME ${target} COMMAND ${target})
  endforeach()
  target_compile_definitions(SkellNativeMagicPreparedScalarTests PRIVATE SKELLY_RUNE_SCALAR=1 SKELLNATIVE_DISABLE_SIMD=1)
endif()

# Prepared runtime dispatch selects the ISA before audio processing and keeps
# the state in the selected object's translation unit. The raw runtime
# adapter remains separate for controls changing every callback.
if(SKELLNATIVE_BUILD_TESTS AND SKELLNATIVE_RUNE_SOURCE)
  add_executable(SkellNativeMagicPreparedDispatchTests tests/MagicPilotTests.cpp)
  target_compile_definitions(SkellNativeMagicPreparedDispatchTests PRIVATE SKELLNATIVE_MAGIC_RUNTIME=1 SKELLNATIVE_MAGIC_PREPARED=1)
  target_link_libraries(SkellNativeMagicPreparedDispatchTests PRIVATE SkellNativeDSP SkellNativeMagicAuto)
  if(MSVC)
    target_compile_options(SkellNativeMagicPreparedDispatchTests PRIVATE /W4 /WX /fp:strict)
  else()
    target_compile_options(SkellNativeMagicPreparedDispatchTests PRIVATE -Wall -Wextra -Wpedantic -Werror -fno-exceptions -fno-fast-math -ffp-contract=off)
  endif()
  add_test(NAME SkellNativeMagicPreparedDispatchTests COMMAND SkellNativeMagicPreparedDispatchTests)
endif()

set(SKELLNATIVE_PORT_SPACER_SOURCE "" CACHE PATH "Pinned Spacer source for generated DSP comparison")
if(SKELLNATIVE_BUILD_TESTS AND SKELLNATIVE_PORT_SPACER_SOURCE AND SKELLNATIVE_SNAP_SOURCE AND SKELLNATIVE_RUNE_SOURCE)
  get_filename_component(SKELL_PORT_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
  include("${SKELL_PORT_REPO_ROOT}/cmake/SkellLanguagePorts.cmake")
  skell_language_ports(SkellLanguagePortsGenerated "${SKELLNATIVE_RUNE_SOURCE}" "${SKELLNATIVE_PORT_SPACER_SOURCE}" "${SKELLNATIVE_SNAP_SOURCE}")
  add_executable(SkellLanguagePortParity tests/LanguagePortParity.cpp)
  add_dependencies(SkellLanguagePortParity SkellLanguagePortsGenerated SkellSnapPilot_baseline)
  target_include_directories(SkellLanguagePortParity PRIVATE "${SKELL_LANGUAGE_PORT_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/snap-baseline" "${SKELLNATIVE_PORT_SPACER_SOURCE}/Source")
  target_link_libraries(SkellLanguagePortParity PRIVATE SkellNativeDSP)
  if(MSVC)
    target_compile_options(SkellLanguagePortParity PRIVATE /fp:strict)
  else()
    target_compile_options(SkellLanguagePortParity PRIVATE -fno-fast-math -ffp-contract=off)
  endif()
  add_test(NAME SkellLanguagePortParity COMMAND SkellLanguagePortParity)
endif()

if(SKELLNATIVE_BUILD_TESTS AND SKELLNATIVE_PORT_SPACER_SOURCE AND SKELLNATIVE_SNAP_SOURCE AND SKELLNATIVE_RUNE_SOURCE)
  foreach(target SkellLanguagePortScalarParity SkellWholeEngineBench)
    if(target STREQUAL "SkellWholeEngineBench")
      set(source tests/WholeEngineBench.cpp)
    else()
      set(source tests/LanguagePortParity.cpp)
    endif()
    add_executable(${target} "${source}")
    add_dependencies(${target} SkellLanguagePortsGenerated SkellSnapPilot_baseline)
    target_include_directories(${target} PRIVATE "${SKELL_LANGUAGE_PORT_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/snap-baseline" "${SKELLNATIVE_PORT_SPACER_SOURCE}/Source")
    target_link_libraries(${target} PRIVATE SkellNativeDSP)
    if(MSVC)
      target_compile_options(${target} PRIVATE /fp:strict)
    else()
      target_compile_options(${target} PRIVATE -fno-fast-math -ffp-contract=off)
    endif()
    add_test(NAME ${target} COMMAND ${target})
  endforeach()
  target_compile_definitions(SkellLanguagePortScalarParity PRIVATE SKELLY_KERNEL_SCALAR=1)
endif()
