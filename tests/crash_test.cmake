# Runs the child program of the crash log tests and checks its exit code, its log file and its
# stderr (decision 652). In the mode `fault` the first stack address must lie in the function that
# crashed. In the mode `pipe` the child closes its stderr, so only the exit code and the log count:
#   cmake -D CHILD=<program> -D MODE=<mode> -D CODE=<regular expression> -D LOG=<file>
#         -P crash_test.cmake

file(REMOVE "${LOG}")
execute_process(COMMAND "${CHILD}" "${LOG}" "${MODE}"
    RESULT_VARIABLE exit_code
    OUTPUT_VARIABLE stdout_text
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
if(NOT MODE STREQUAL "pipe" AND NOT stderr_text MATCHES "${block}")
    message(FATAL_ERROR "stderr does not end with the crash block:\n${stderr_text}")
endif()

if(MODE STREQUAL "fault")
    if(NOT stdout_text MATCHES "^fault (${hex})\r?\n")
        message(FATAL_ERROR "stdout does not name the address of the function:\n${stdout_text}")
    endif()
    set(function "${CMAKE_MATCH_1}")
    string(REGEX MATCH "\\[crash\\] stack (${hex})" first_address "${log_text}")
    math(EXPR offset "${CMAKE_MATCH_1} - ${function}")
    # faultHere of crash_child.cpp is shorter than this in every build.
    set(function_size 256)
    if(offset LESS 0 OR NOT offset LESS function_size)
        message(FATAL_ERROR
            "the first stack address ${CMAKE_MATCH_1} is not in the function at ${function}:\n"
            "${log_text}")
    endif()
endif()
