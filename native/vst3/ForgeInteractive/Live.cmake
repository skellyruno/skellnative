# Optional latency-bearing vocal suite; keep existing pilots unchanged.
set(SKELLFORGE_LIVE_SOURCE "" CACHE PATH "Pinned local hybrid Forge checkout")
set(SKELLFORGE_CORE_SOURCE "" CACHE PATH "Pinned SkellCore checkout")
set(SKELLFORGE_FLANG_SOURCE "" CACHE PATH "Pinned SkellFlang checkout")
if(SKELLFORGE_LIVE_SOURCE)
  if(NOT SKELLFORGE_CORE_SOURCE OR NOT SKELLFORGE_FLANG_SOURCE)
    message(FATAL_ERROR "Hybrid requires exact local Core and Flang source")
  endif()
  set(fh_dir "${CMAKE_CURRENT_BINARY_DIR}/forge-live")
  set(fh_script "${CMAKE_CURRENT_LIST_DIR}/../../../tools/generate_forge_live.py")
  file(GLOB fh_inputs CONFIGURE_DEPENDS "${SKELLFORGE_LIVE_SOURCE}/skellforge/*.py")
  set(fh_sources "${fh_dir}/hybrid.cpp" "${fh_dir}/host.cpp")
  foreach(i 00 01 02 03 04)
    list(APPEND fh_sources "${fh_dir}/forge_stage_${i}.cpp")
  endforeach()
  set(fh_outputs ${fh_sources} "${fh_dir}/GeneratedControls.h" "${fh_dir}/GeneratedIdentity.h"
    "${fh_dir}/manifest.json" "${fh_dir}/project.json" "${fh_dir}/presets/factory-default.forgepreset"
    "${fh_dir}/presets/dry-vocal.forgepreset" "${fh_dir}/presets/wide-vocal.forgepreset")
  add_custom_command(OUTPUT ${fh_outputs}
    COMMAND "${Python3_EXECUTABLE}" "${fh_script}" "${SKELLFORGE_LIVE_SOURCE}" "${SKELLFORGE_CORE_SOURCE}" "${SKELLFORGE_FLANG_SOURCE}" "${fh_dir}"
    DEPENDS "${fh_script}" ${fh_inputs} VERBATIM)
  add_custom_target(SkellForgeLiveGenerated DEPENDS ${fh_outputs})
  add_library(SkellForgeLiveRuntime STATIC ${fh_sources})
  add_dependencies(SkellForgeLiveRuntime SkellForgeLiveGenerated)
  target_include_directories(SkellForgeLiveRuntime PRIVATE "${SKELLFORGE_CORE_SOURCE}/SkellCore/include" "${SKELLFORGE_FLANG_SOURCE}/Source")
  target_compile_features(SkellForgeLiveRuntime PRIVATE cxx_std_17)
  set(saved_run_validator "${SMTG_RUN_VST_VALIDATOR}")
  set(SMTG_RUN_VST_VALIDATOR OFF)
  smtg_add_vst3plugin(SkellForgeVocalLiveDev PACKAGE_NAME "Skell Forge Vocal Suite Live DEV"
    "${CMAKE_CURRENT_LIST_DIR}/Processor.cpp" "${CMAKE_CURRENT_LIST_DIR}/Controller.cpp" "${CMAKE_CURRENT_LIST_DIR}/Factory.cpp")
  set(SMTG_RUN_VST_VALIDATOR "${saved_run_validator}")
  add_dependencies(SkellForgeVocalLiveDev SkellForgeLiveGenerated validator)
  target_include_directories(SkellForgeVocalLiveDev PRIVATE "${fh_dir}")
  target_link_libraries(SkellForgeVocalLiveDev PRIVATE SkellForgeLiveRuntime sdk SkellNativeDSP SkellDrawControls user32 gdi32)
  target_compile_features(SkellForgeVocalLiveDev PRIVATE cxx_std_17)
  add_custom_command(TARGET SkellForgeVocalLiveDev POST_BUILD
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/../../../tools/normalize_moduleinfo.py"
      "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>" --product "Skell Forge Vocal Suite Live DEV" VERBATIM)
  add_executable(SkellForgeVocalLiveBinaryTests "${CMAKE_CURRENT_LIST_DIR}/HybridTests.cpp"
    "${SDK_ROOT}/public.sdk/source/common/memorystream.cpp"
    "${SDK_ROOT}/public.sdk/source/vst/hosting/module_win32.cpp"
    "${SDK_ROOT}/public.sdk/source/vst/hosting/plugprovider.cpp"
    "${SDK_ROOT}/public.sdk/source/vst/hosting/parameterchanges.cpp")
  add_dependencies(SkellForgeVocalLiveBinaryTests SkellForgeVocalLiveDev)
  target_include_directories(SkellForgeVocalLiveBinaryTests PRIVATE "${fh_dir}")
  target_compile_features(SkellForgeVocalLiveBinaryTests PRIVATE cxx_std_17)
  target_link_libraries(SkellForgeVocalLiveBinaryTests PRIVATE SkellForgeLiveRuntime sdk_hosting user32 gdi32)
  if(MSVC)
    foreach(target SkellForgeVocalLiveDev SkellForgeVocalLiveBinaryTests SkellForgeLiveRuntime)
      target_compile_options(${target} PRIVATE /fp:strict)
    endforeach()
  endif()
  add_test(NAME SkellForgeVocalLiveBinaryTests COMMAND SkellForgeVocalLiveBinaryTests
    "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>/Skell Forge Vocal Suite Live DEV.vst3"
    "${fh_dir}/presets" "${CMAKE_BINARY_DIR}/forge-live-screenshots")
  add_test(NAME SkellForgeVocalLiveOfficialValidator COMMAND $<TARGET_FILE:validator>
    "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>/Skell Forge Vocal Suite Live DEV.vst3")
  set_tests_properties(SkellForgeVocalLiveOfficialValidator SkellForgeVocalLiveBinaryTests PROPERTIES TIMEOUT 240)
endif()
