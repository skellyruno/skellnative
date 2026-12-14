# Separate interactive DEV build; preserve the fixed pilot and all released identities.
set(SKELLFORGE_INTERACTIVE_SOURCE "" CACHE PATH "Pinned local interactive Forge checkout")
if(SKELLFORGE_INTERACTIVE_SOURCE)
  set(fi_dir "${CMAKE_CURRENT_BINARY_DIR}/forge-interactive")
  set(fi_script "${CMAKE_CURRENT_LIST_DIR}/../../../tools/generate_forge_interactive.py")
  set(fi_inputs)
  foreach(name __init__ factory factory_v2 factory_dsp factory_prompt factory_identity factory_interactive factory_control_header)
    list(APPEND fi_inputs "${SKELLFORGE_INTERACTIVE_SOURCE}/skellforge/${name}.py")
  endforeach()
  set(fi_outputs "${fi_dir}/graph.cpp" "${fi_dir}/GeneratedControls.h" "${fi_dir}/GeneratedIdentity.h" "${fi_dir}/manifest.json")
  add_custom_command(OUTPUT ${fi_outputs}
    COMMAND "${Python3_EXECUTABLE}" "${fi_script}" "${SKELLFORGE_INTERACTIVE_SOURCE}" "${fi_dir}"
    DEPENDS "${fi_script}" ${fi_inputs} VERBATIM)
  add_custom_target(SkellForgeInteractiveGenerated DEPENDS ${fi_outputs})
  set(saved_run_validator "${SMTG_RUN_VST_VALIDATOR}")
  set(SMTG_RUN_VST_VALIDATOR OFF)
  smtg_add_vst3plugin(SkellForgeInteractiveDev PACKAGE_NAME "Skell Forge Interactive DEV"
    "${CMAKE_CURRENT_LIST_DIR}/Processor.cpp" "${CMAKE_CURRENT_LIST_DIR}/Controller.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Factory.cpp" "${fi_dir}/graph.cpp")
  set(SMTG_RUN_VST_VALIDATOR "${saved_run_validator}")
  add_dependencies(SkellForgeInteractiveDev SkellForgeInteractiveGenerated validator)
  target_include_directories(SkellForgeInteractiveDev PRIVATE "${fi_dir}")
  target_link_libraries(SkellForgeInteractiveDev PRIVATE sdk SkellNativeDSP SkellDrawControls user32 gdi32)
  target_compile_features(SkellForgeInteractiveDev PRIVATE cxx_std_17)
  target_compile_options(SkellForgeInteractiveDev PRIVATE /fp:strict)
  add_custom_command(TARGET SkellForgeInteractiveDev POST_BUILD
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/../../../tools/normalize_moduleinfo.py"
      "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>" --product "Skell Forge Interactive DEV" VERBATIM)
  add_test(NAME SkellForgeInteractiveOfficialValidator COMMAND $<TARGET_FILE:validator>
    "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>/Skell Forge Interactive DEV.vst3")
  add_executable(SkellForgeInteractiveContractTests "${CMAKE_CURRENT_LIST_DIR}/ContractTests.cpp")
  target_compile_features(SkellForgeInteractiveContractTests PRIVATE cxx_std_17)
  add_test(NAME SkellForgeInteractiveContractTests COMMAND SkellForgeInteractiveContractTests)
  add_executable(SkellForgeInteractiveBinaryTests "${CMAKE_CURRENT_LIST_DIR}/BinaryTests.cpp"
    "${SDK_ROOT}/public.sdk/source/common/memorystream.cpp"
    "${SDK_ROOT}/public.sdk/source/vst/hosting/module_win32.cpp"
    "${SDK_ROOT}/public.sdk/source/vst/hosting/plugprovider.cpp"
    "${SDK_ROOT}/public.sdk/source/vst/hosting/parameterchanges.cpp")
  add_dependencies(SkellForgeInteractiveBinaryTests SkellForgeInteractiveDev)
  target_include_directories(SkellForgeInteractiveBinaryTests PRIVATE "${fi_dir}")
  target_compile_features(SkellForgeInteractiveBinaryTests PRIVATE cxx_std_17)
  target_link_libraries(SkellForgeInteractiveBinaryTests PRIVATE sdk_hosting user32 gdi32)
  add_test(NAME SkellForgeInteractiveBinaryTests COMMAND SkellForgeInteractiveBinaryTests
    "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>/Skell Forge Interactive DEV.vst3" "${CMAKE_BINARY_DIR}/forge-screenshots")
  set_tests_properties(SkellForgeInteractiveOfficialValidator SkellForgeInteractiveBinaryTests PROPERTIES TIMEOUT 180)
  if(TARGET SkellPublicVst3Build)
    add_dependencies(SkellPublicVst3Build SkellForgeInteractiveDev SkellForgeInteractiveContractTests SkellForgeInteractiveBinaryTests)
  endif()
endif()
