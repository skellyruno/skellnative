# Optional fixed-prompt DEV VST3. No new SDK dependency; reuse the parent target.
set(SKELLFORGE_SOURCE "" CACHE PATH "Exact local SkellForge V5 checkout for fixed graph pilot")
if(SKELLFORGE_SOURCE)
  set(forge_generated "${CMAKE_CURRENT_BINARY_DIR}/ForgePilotGenerated.cpp")
  set(forge_generator "${CMAKE_CURRENT_LIST_DIR}/../../../tools/generate_forge_pilot.py")
  add_custom_command(OUTPUT "${forge_generated}"
    COMMAND "${Python3_EXECUTABLE}" "${forge_generator}" "${SKELLFORGE_SOURCE}" "${forge_generated}"
    DEPENDS "${forge_generator}"
      "${SKELLFORGE_SOURCE}/skellforge/__init__.py"
      "${SKELLFORGE_SOURCE}/skellforge/factory_prompt.py"
      "${SKELLFORGE_SOURCE}/skellforge/factory_dsp.py"
      "${SKELLFORGE_SOURCE}/skellforge/factory_v2.py" VERBATIM)
  add_custom_target(SkellForgePilotGenerated DEPENDS "${forge_generated}")
  set(saved_run_validator "${SMTG_RUN_VST_VALIDATOR}")
  set(SMTG_RUN_VST_VALIDATOR OFF)
  smtg_add_vst3plugin(SkellForgeGraphDev PACKAGE_NAME "Skell Forge Graph DEV"
    "${CMAKE_CURRENT_LIST_DIR}/ForgePilot.cpp" "${forge_generated}")
  set(SMTG_RUN_VST_VALIDATOR "${saved_run_validator}")
  add_dependencies(SkellForgeGraphDev SkellForgePilotGenerated validator)
  target_link_libraries(SkellForgeGraphDev PRIVATE sdk SkellNativeDSP)
  target_compile_features(SkellForgeGraphDev PRIVATE cxx_std_17)
  add_custom_command(TARGET SkellForgeGraphDev POST_BUILD
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/../../../tools/normalize_moduleinfo.py"
      "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>" --product "Skell Forge Graph DEV" VERBATIM)
  add_test(NAME SkellForgeGraphOfficialValidator COMMAND $<TARGET_FILE:validator>
    "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>/Skell Forge Graph DEV.vst3")
  add_executable(SkellForgeGraphRuntimeTests "${CMAKE_CURRENT_LIST_DIR}/RuntimeTests.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/AllocationGuard.cpp" "${forge_generated}")
  add_dependencies(SkellForgeGraphRuntimeTests SkellForgePilotGenerated)
  target_link_libraries(SkellForgeGraphRuntimeTests PRIVATE SkellNativeDSP)
  if(MSVC)
    target_compile_options(SkellForgeGraphRuntimeTests PRIVATE /W4 /WX /fp:strict)
  else()
    target_compile_options(SkellForgeGraphRuntimeTests PRIVATE -Wall -Wextra -Werror -ffp-contract=off)
  endif()
  add_test(NAME SkellForgeGraphRuntimeTests COMMAND SkellForgeGraphRuntimeTests)
  add_executable(SkellForgeGraphBinaryTest "${CMAKE_CURRENT_LIST_DIR}/BinaryTests.cpp"
    "${SDK_ROOT}/public.sdk/source/common/memorystream.cpp"
    "${SDK_ROOT}/public.sdk/source/vst/hosting/module_win32.cpp"
    "${SDK_ROOT}/public.sdk/source/vst/hosting/plugprovider.cpp")
  target_link_libraries(SkellForgeGraphBinaryTest PRIVATE sdk_hosting user32 gdi32)
  target_compile_features(SkellForgeGraphBinaryTest PRIVATE cxx_std_17)
  add_dependencies(SkellForgeGraphBinaryTest SkellForgeGraphDev)
  add_test(NAME SkellForgeGraphBinaryTest COMMAND SkellForgeGraphBinaryTest
    "${CMAKE_BINARY_DIR}/VST3/$<CONFIG>/Skell Forge Graph DEV.vst3")
  set_tests_properties(SkellForgeGraphBinaryTest SkellForgeGraphOfficialValidator PROPERTIES TIMEOUT 180)
  if(TARGET SkellPublicVst3Build)
    add_dependencies(SkellPublicVst3Build SkellForgeGraphDev SkellForgeGraphRuntimeTests SkellForgeGraphBinaryTest)
  endif()
endif()
