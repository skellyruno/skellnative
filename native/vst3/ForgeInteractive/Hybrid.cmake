# Optional latency-bearing vocal suite; keep existing pilots unchanged.
set(SKELLFORGE_HYBRID_SOURCE "" CACHE PATH "Pinned local hybrid Forge checkout")
set(SKELLFORGE_CORE_SOURCE "" CACHE PATH "Pinned SkellCore checkout")
set(SKELLFORGE_FLANG_SOURCE "" CACHE PATH "Pinned SkellFlang checkout")
if(SKELLFORGE_HYBRID_SOURCE)
  if(NOT SKELLFORGE_CORE_SOURCE OR NOT SKELLFORGE_FLANG_SOURCE)
    message(FATAL_ERROR "Hybrid requires exact local Core and Flang source")
  endif()
  set(fh_dir "${CMAKE_CURRENT_BINARY_DIR}/forge-hybrid")
  set(fh_script "${CMAKE_CURRENT_LIST_DIR}/../../../tools/generate_forge_hybrid.py")
  file(GLOB fh_inputs CONFIGURE_DEPENDS "${SKELLFORGE_HYBRID_SOURCE}/skellforge/*.py")
  set(fh_sources "${fh_dir}/hybrid.cpp" "${fh_dir}/host.cpp")
  foreach(i 00 01 02 03 04)
    list(APPEND fh_sources "${fh_dir}/forge_stage_${i}.cpp")
  endforeach()
  set(fh_outputs ${fh_sources} "${fh_dir}/GeneratedControls.h" "${fh_dir}/GeneratedIdentity.h"
    "${fh_dir}/manifest.json" "${fh_dir}/presets/factory-default.forgepreset"
    "${fh_dir}/presets/dry-vocal.forgepreset" "${fh_dir}/presets/wide-vocal.forgepreset")
  add_custom_command(OUTPUT ${fh_outputs}
    COMMAND "${Python3_EXECUTABLE}" "${fh_script}" "${SKELLFORGE_HYBRID_SOURCE}" "${SKELLFORGE_CORE_SOURCE}" "${SKELLFORGE_FLANG_SOURCE}" "${fh_dir}"
    DEPENDS "${fh_script}" ${fh_inputs} "${SKELLFORGE_HYBRID_SOURCE}/examples/forge-hybrid-vocal.json" VERBATIM)
  add_custom_target(SkellForgeHybridGenerated DEPENDS ${fh_outputs})
  add_library(SkellForgeHybridRuntime STATIC ${fh_sources})
  add_dependencies(SkellForgeHybridRuntime SkellForgeHybridGenerated)
  target_include_directories(SkellForgeHybridRuntime PRIVATE "${SKELLFORGE_CORE_SOURCE}/SkellCore/include" "${SKELLFORGE_FLANG_SOURCE}/Source")
  target_compile_features(SkellForgeHybridRuntime PRIVATE cxx_std_17)
  set(saved_run_validator "${SMTG_RUN_VST_VALIDATOR}")
  set(SMTG_RUN_VST_VALIDATOR OFF)
  smtg_add_vst3plugin(SkellForgeVocalDev PACKAGE_NAME "Skell Forge Vocal Suite DEV"
    "${CMAKE_CURRENT_LIST_DIR}/Processor.cpp" "${CMAKE_CURRENT_LIST_DIR}/Controller.cpp" "${CMAKE_CURRENT_LIST_DIR}/Factory.cpp")
  set(SMTG_RUN_VST_VALIDATOR "${saved_run_validator}")
  add_dependencies(SkellForgeVocalDev SkellForgeHybridGenerated validator)
  target_include_directories(SkellForgeVocalDev PRIVATE "${fh_dir}")
  target_link_libraries(SkellForgeVocalDev PRIVATE SkellForgeHybridRuntime sdk SkellNativeDSP SkellDrawControls user32 gdi32)
  target_compile_features(SkellForgeVocalDev PRIVATE cxx_std_17)
  add_custom_command(TARGET SkellForgeVocalDev POST_BUILD
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/../../../tools/normalize_moduleinfo.py"
      "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>" --product "Skell Forge Vocal Suite DEV" VERBATIM)
  add_executable(SkellForgeVocalBinaryTests "${CMAKE_CURRENT_LIST_DIR}/HybridTests.cpp"
    "${SDK_ROOT}/public.sdk/source/common/memorystream.cpp"
    "${SDK_ROOT}/public.sdk/source/vst/hosting/module_win32.cpp"
    "${SDK_ROOT}/public.sdk/source/vst/hosting/plugprovider.cpp"
    "${SDK_ROOT}/public.sdk/source/vst/hosting/parameterchanges.cpp")
  add_dependencies(SkellForgeVocalBinaryTests SkellForgeVocalDev)
  target_include_directories(SkellForgeVocalBinaryTests PRIVATE "${fh_dir}")
  target_compile_features(SkellForgeVocalBinaryTests PRIVATE cxx_std_17)
  target_link_libraries(SkellForgeVocalBinaryTests PRIVATE SkellForgeHybridRuntime sdk_hosting user32 gdi32)
  if(MSVC)
    foreach(target SkellForgeVocalDev SkellForgeVocalBinaryTests SkellForgeHybridRuntime)
      target_compile_options(${target} PRIVATE /fp:strict)
    endforeach()
  endif()
  add_test(NAME SkellForgeVocalBinaryTests COMMAND SkellForgeVocalBinaryTests
    "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>/Skell Forge Vocal Suite DEV.vst3"
    "${fh_dir}/presets" "${CMAKE_BINARY_DIR}/forge-vocal-screenshots")
  add_test(NAME SkellForgeVocalOfficialValidator COMMAND $<TARGET_FILE:validator>
    "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>/Skell Forge Vocal Suite DEV.vst3")
  set_tests_properties(SkellForgeVocalOfficialValidator SkellForgeVocalBinaryTests PROPERTIES TIMEOUT 240)
endif()
