# Optional explicit-graph product. Reuse the qualified interactive host adapter.
set(SKELLFORGE_PARALLEL_SOURCE "" CACHE PATH "Pinned local explicit graph Forge checkout")
if(SKELLFORGE_PARALLEL_SOURCE)
  set(fp_dir "${CMAKE_CURRENT_BINARY_DIR}/forge-parallel")
  set(fp_script "${CMAKE_CURRENT_LIST_DIR}/../../../tools/generate_forge_parallel.py")
  set(fp_inputs "${SKELLFORGE_PARALLEL_SOURCE}/examples/forge-parallel-color.json")
  foreach(name __init__ factory factory_v2 factory_dsp factory_prompt factory_identity factory_interactive factory_control_header factory_project)
    list(APPEND fp_inputs "${SKELLFORGE_PARALLEL_SOURCE}/skellforge/${name}.py")
  endforeach()
  set(fp_outputs "${fp_dir}/graph.cpp" "${fp_dir}/GeneratedControls.h" "${fp_dir}/GeneratedIdentity.h"
    "${fp_dir}/manifest.json" "${fp_dir}/presets/factory-default.forgepreset"
    "${fp_dir}/presets/warm-color.forgepreset" "${fp_dir}/presets/clean-blend.forgepreset")
  add_custom_command(OUTPUT ${fp_outputs}
    COMMAND "${Python3_EXECUTABLE}" "${fp_script}" "${SKELLFORGE_PARALLEL_SOURCE}" "${fp_dir}"
    DEPENDS "${fp_script}" ${fp_inputs} VERBATIM)
  add_custom_target(SkellForgeParallelGenerated DEPENDS ${fp_outputs})
  set(saved_run_validator "${SMTG_RUN_VST_VALIDATOR}")
  set(SMTG_RUN_VST_VALIDATOR OFF)
  smtg_add_vst3plugin(SkellForgeParallelDev PACKAGE_NAME "Skell Forge Parallel Color DEV"
    "${CMAKE_CURRENT_LIST_DIR}/Processor.cpp" "${CMAKE_CURRENT_LIST_DIR}/Controller.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Factory.cpp" "${fp_dir}/graph.cpp")
  set(SMTG_RUN_VST_VALIDATOR "${saved_run_validator}")
  add_dependencies(SkellForgeParallelDev SkellForgeParallelGenerated validator)
  target_include_directories(SkellForgeParallelDev PRIVATE "${fp_dir}")
  target_link_libraries(SkellForgeParallelDev PRIVATE sdk SkellNativeDSP SkellDrawControls user32 gdi32)
  target_compile_features(SkellForgeParallelDev PRIVATE cxx_std_17)
  if(MSVC)
    target_compile_options(SkellForgeParallelDev PRIVATE /fp:strict)
  endif()
  add_custom_command(TARGET SkellForgeParallelDev POST_BUILD
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/../../../tools/normalize_moduleinfo.py"
      "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>" --product "Skell Forge Parallel Color DEV" VERBATIM)
  add_test(NAME SkellForgeParallelOfficialValidator COMMAND $<TARGET_FILE:validator>
    "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>/Skell Forge Parallel Color DEV.vst3")
  add_executable(SkellForgeParallelBinaryTests "${CMAKE_CURRENT_LIST_DIR}/ParallelTests.cpp"
    "${SDK_ROOT}/public.sdk/source/common/memorystream.cpp"
    "${SDK_ROOT}/public.sdk/source/vst/hosting/module_win32.cpp"
    "${SDK_ROOT}/public.sdk/source/vst/hosting/plugprovider.cpp"
    "${SDK_ROOT}/public.sdk/source/vst/hosting/parameterchanges.cpp")
  add_dependencies(SkellForgeParallelBinaryTests SkellForgeParallelDev)
  target_include_directories(SkellForgeParallelBinaryTests PRIVATE "${fp_dir}")
  target_compile_features(SkellForgeParallelBinaryTests PRIVATE cxx_std_17)
  target_link_libraries(SkellForgeParallelBinaryTests PRIVATE sdk_hosting user32 gdi32)
  add_test(NAME SkellForgeParallelBinaryTests COMMAND SkellForgeParallelBinaryTests
    "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>/Skell Forge Parallel Color DEV.vst3"
    "${fp_dir}/presets" "${CMAKE_BINARY_DIR}/forge-parallel-screenshots")
  set_tests_properties(SkellForgeParallelOfficialValidator SkellForgeParallelBinaryTests PROPERTIES TIMEOUT 180)
  if(TARGET SkellPublicVst3Build)
    add_dependencies(SkellPublicVst3Build SkellForgeParallelDev SkellForgeParallelBinaryTests)
  endif()
endif()
