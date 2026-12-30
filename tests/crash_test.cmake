# Runs the child program of the crash log tests and checks its exit code, its log file and its
# stderr (decision 652):
#   cmake -D CHILD=<program> -D MODE=<mode> -D CODE=<regular expression> -D LOG=<file>
#         -P crash_test.cmake

file(REMOVE "${LOG}")
execute_process(COMMAND "${CHILD}" "${LOG}" "${MODE}"
    RESULT_VARIABLE exit_code
    ERROR_VARIABLE stderr_text)
# 3 is kCrashExitCode of src/core/crash.h. The number itself is the rule.
if(NOT exit_code STREQUAL "3")
    message(FATAL_ERROR "the exit code is ${exit_code}, not 3\n${stderr_text}")
endif()

set(hex "0x[0-9a-f]+")
string(CONCAT block
    "\\[crash\\] [^\n]+ [0-9]+\\.[0-9]+\\.[0-9]+\n"
    "\\[crash\\] os [^\n]+ (arm64|x64)\n"
    "\\[crash\\] code ${CODE}\n"
    "\\[crash\\] base ${hex}\n"
    "\\[crash\\] stack( ${hex})+\n$")

# The log stream writes "\r\n" on Windows. The handler writes the block as it is.
file(READ "${LOG}" log_text)
if(NOT log_text MATCHES "^\\[info\\] before the crash\r?\n${block}")
    message(FATAL_ERROR "the log file does not end with the crash block:\n${log_text}")
endif()
if(NOT stderr_text MATCHES "${block}")
    message(FATAL_ERROR "stderr does not end with the crash block:\n${stderr_text}")
endif()
