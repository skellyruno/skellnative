function(skell_language_ports target lang spacer snap)
  set(root "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/..")
  # CMAKE_CURRENT_FUNCTION_LIST_DIR introduced in CMake 3.17; use the project
  # source's known native or native/vst3 parent via an explicit global variable.
  set(root "${SKELL_PORT_REPO_ROOT}")
  set(out "${CMAKE_CURRENT_BINARY_DIR}/language-ports")
  set(files "${out}/SpacerKernelF32.hpp" "${out}/SnapKernelF32.hpp" "${out}/SnapKernelF64.hpp"
            "${out}/ZeroLatencyEngineLang.h" "${out}/SnapCoreLang.h")
  add_custom_command(OUTPUT ${files}
    COMMAND "${Python3_EXECUTABLE}" -B -m tools.generate_language_ports "${lang}" "${spacer}" "${snap}" "${out}"
    WORKING_DIRECTORY "${root}"
    DEPENDS "${root}/tools/generate_language_ports.py" "${root}/tools/recover_snap_core.py"
      "${root}/native/migration/SpacerLive.rune.skell" "${root}/native/migration/SnapAudio.rune.skell"
      "${root}/native/migration/SnapControl.rune.skell" "${lang}/skelllang/rune_kernel.py" "${lang}/skelllang/rune.py"
      "${lang}/skelllang/rune_ir.py" "${spacer}/Source/ZeroLatencyEngine.h"
      "${snap}/audition/skell-snap-dsp-only.patch" VERBATIM)
  add_custom_target(${target} DEPENDS ${files})
  set(SKELL_LANGUAGE_PORT_DIR "${out}" PARENT_SCOPE)
endfunction()
