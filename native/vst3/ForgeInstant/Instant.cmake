# Build one reusable adapter, never compile code from a customer's graph pack.
set(SKELLFORGE_INSTANT_SOURCE "" CACHE PATH "Pinned Forge source for Instant engine")
if(SKELLFORGE_INSTANT_SOURCE)
  set(idir "${CMAKE_CURRENT_BINARY_DIR}/forge-instant")
  if(NOT EXISTS "${idir}/instant.cpp")
    execute_process(COMMAND "${Python3_EXECUTABLE}" -m skellforge.factory_instant "${idir}" WORKING_DIRECTORY "${SKELLFORGE_INSTANT_SOURCE}" COMMAND_ERROR_IS_FATAL ANY)
  endif()
  execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/../../../tools/derive_instant_adapter.py"
    "${CMAKE_CURRENT_LIST_DIR}/../ForgeInteractive" "${idir}/adapter" COMMAND_ERROR_IS_FATAL ANY)
  set(saved_validator "${SMTG_RUN_VST_VALIDATOR}")
  set(saved_info "${SMTG_CREATE_MODULE_INFO}")
  set(SMTG_RUN_VST_VALIDATOR OFF)
  set(SMTG_CREATE_MODULE_INFO OFF)
  smtg_add_vst3plugin(SkellForgeInstantAdapter
    "${idir}/adapter/Processor.cpp" "${idir}/adapter/Controller.cpp"
    "${idir}/instant.cpp" "${CMAKE_CURRENT_LIST_DIR}/InstantContract.cpp" "${CMAKE_CURRENT_LIST_DIR}/InstantFactory.cpp")
  set(SMTG_RUN_VST_VALIDATOR "${saved_validator}")
  set(SMTG_CREATE_MODULE_INFO "${saved_info}")
  target_include_directories(SkellForgeInstantAdapter PRIVATE "${idir}" "${CMAKE_CURRENT_LIST_DIR}" "${CMAKE_CURRENT_LIST_DIR}/../ForgeInteractive")
  target_compile_features(SkellForgeInstantAdapter PRIVATE cxx_std_17)
  target_compile_options(SkellForgeInstantAdapter PRIVATE /fp:strict)
  target_link_libraries(SkellForgeInstantAdapter PRIVATE sdk SkellNativeDSP SkellDrawControls user32 gdi32)
  add_dependencies(SkellForgeInstantAdapter validator moduleinfotool)
endif()
