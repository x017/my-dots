# Apply the small dock API extension to the pinned CUI checkout exactly once.
find_program(GIT_PROGRAM git)
if(NOT GIT_PROGRAM)
  message(FATAL_ERROR "Git is required to apply the CUI dock patch")
endif()
execute_process(COMMAND "${GIT_PROGRAM}" -C "${CUI_SOURCE}" apply --reverse --check "${PATCH_FILE}"
                RESULT_VARIABLE applied OUTPUT_QUIET ERROR_QUIET)
if(NOT applied EQUAL 0)
  execute_process(COMMAND "${GIT_PROGRAM}" -C "${CUI_SOURCE}" apply --check "${PATCH_FILE}"
                  RESULT_VARIABLE compatible OUTPUT_QUIET ERROR_QUIET)
  if(NOT compatible EQUAL 0)
    message(FATAL_ERROR "The pinned CUI dock patch cannot be applied to ${CUI_SOURCE}")
  endif()
  execute_process(COMMAND "${GIT_PROGRAM}" -C "${CUI_SOURCE}" apply "${PATCH_FILE}" RESULT_VARIABLE result)
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "Failed to apply the CUI dock patch")
  endif()
endif()
