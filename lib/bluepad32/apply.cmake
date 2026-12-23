# Apply PATCH once: re-running the configure step must not fail.
execute_process(COMMAND git apply --reverse --check ${PATCH} RESULT_VARIABLE applied OUTPUT_QUIET ERROR_QUIET)
if(NOT applied EQUAL 0)
  execute_process(COMMAND git apply ${PATCH} COMMAND_ERROR_IS_FATAL ANY)
endif()
