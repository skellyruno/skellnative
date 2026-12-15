# Generated original graph; no fetch, no reused DSP dependencies.
set(SKELLFORGE_GENERATED_DIR "" CACHE PATH "Reviewed generated source directory")
if(SKELLFORGE_GENERATED_DIR)
  set(fh_dir "${SKELLFORGE_GENERATED_DIR}")
  file(READ "${fh_dir}/product.txt" fh_product)
  if(NOT fh_product MATCHES "^Skell Forge [0-9A-F]+ DEV$")
    message(FATAL_ERROR "Invalid generated product name")
  endif()
  file(GLOB fh_sources CONFIGURE_DEPENDS "${fh_dir}/*.cpp")
  if(NOT EXISTS "${fh_dir}/host.cpp" OR NOT EXISTS "${fh_dir}/GeneratedIdentity.h")
    message(FATAL_ERROR "Missing generated contract")
  endif()
  add_library(SkellForgeGeneratedRuntime STATIC ${fh_sources})
  target_compile_features(SkellForgeGeneratedRuntime PRIVATE cxx_std_17)
  set(saved_run_validator "${SMTG_RUN_VST_VALIDATOR}")
  set(SMTG_RUN_VST_VALIDATOR OFF)
  smtg_add_vst3plugin(SkellForgeGeneratedDev PACKAGE_NAME "${fh_product}"
    "${CMAKE_CURRENT_LIST_DIR}/Processor.cpp" "${CMAKE_CURRENT_LIST_DIR}/Controller.cpp" "${CMAKE_CURRENT_LIST_DIR}/Factory.cpp")
  set(SMTG_RUN_VST_VALIDATOR "${saved_run_validator}")
  add_dependencies(SkellForgeGeneratedDev validator)
  target_include_directories(SkellForgeGeneratedDev PRIVATE "${fh_dir}")
  target_link_libraries(SkellForgeGeneratedDev PRIVATE SkellForgeGeneratedRuntime sdk SkellNativeDSP SkellDrawControls user32 gdi32)
  target_compile_features(SkellForgeGeneratedDev PRIVATE cxx_std_17)
  add_custom_command(TARGET SkellForgeGeneratedDev POST_BUILD
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/../../../tools/normalize_generated_forge.py"
      "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>" "${fh_dir}" VERBATIM)
  add_executable(SkellForgeGeneratedBinaryTests "${CMAKE_CURRENT_LIST_DIR}/HybridTests.cpp"
    "${SDK_ROOT}/public.sdk/source/common/memorystream.cpp"
    "${SDK_ROOT}/public.sdk/source/vst/hosting/module_win32.cpp"
    "${SDK_ROOT}/public.sdk/source/vst/hosting/plugprovider.cpp"
    "${SDK_ROOT}/public.sdk/source/vst/hosting/parameterchanges.cpp")
  add_dependencies(SkellForgeGeneratedBinaryTests SkellForgeGeneratedDev)
  target_include_directories(SkellForgeGeneratedBinaryTests PRIVATE "${fh_dir}")
  target_compile_features(SkellForgeGeneratedBinaryTests PRIVATE cxx_std_17)
  target_link_libraries(SkellForgeGeneratedBinaryTests PRIVATE SkellForgeGeneratedRuntime sdk_hosting user32 gdi32)
  if(MSVC)
    foreach(target SkellForgeGeneratedDev SkellForgeGeneratedBinaryTests SkellForgeGeneratedRuntime)
      target_compile_options(${target} PRIVATE /fp:strict)
    endforeach()
  endif()
  add_test(NAME SkellForgeGeneratedBinaryTests COMMAND SkellForgeGeneratedBinaryTests
    "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>/${fh_product}.vst3"
    "${fh_dir}/presets" "${CMAKE_BINARY_DIR}/forge-generated-screenshots")
  add_test(NAME SkellForgeGeneratedOfficialValidator COMMAND $<TARGET_FILE:validator>
    "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>/${fh_product}.vst3")
  set_tests_properties(SkellForgeGeneratedOfficialValidator SkellForgeGeneratedBinaryTests PROPERTIES TIMEOUT 240)
endif()
