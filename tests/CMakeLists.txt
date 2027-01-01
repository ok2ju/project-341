# The test programs (ADR 13). p341_tests holds the tests outside tests/acceptance/. Each folder
# under tests/acceptance/ is one more program.

add_subdirectory(support)

# doctest's script. It runs after the link step, asks the program for its test cases and writes
# one ctest test for each. With TEST_ADD_LABELS the doctest suite of a case becomes its ctest
# label, so a case in the suite `slow` or `timing` gets that label. add_test_cases.cmake checks
# the case names first and then runs it.
set(P341_DOCTEST_ADD_TESTS "${doctest_SOURCE_DIR}/scripts/cmake/doctestAddTests.cmake")
set(P341_ADD_TEST_CASES "${CMAKE_CURRENT_SOURCE_DIR}/add_test_cases.cmake")

# p341_add_test_program(<name> [LABELS <label>...] SOURCES <file>...)
#
# Adds the test program <name> and these ctest tests:
# - <name>/<case> for every test case, with the labels of LABELS and the suite of the case;
# - <name>.build, with the labels of LABELS and the label `build`. It builds the program again
#   and fails when the program does not compile. Build presets pass `-k 0`, so one red program
#   does not stop the others, and <name>.build is then the one failing test. Without it a stale
#   program would still pass (decision 36). It runs before the cases of its program, and the
#   `timing` test preset selects the label `build` so that it runs there too.
function(p341_add_test_program name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "LABELS;SOURCES")

    add_executable(${name} ${arg_SOURCES})
    target_link_libraries(${name} PRIVATE doctest::doctest_with_main p341_test_support)
    p341_project_target(${name})

    # DEPENDS only orders the tests: the cases still run when <name>.build fails.
    # A doctest filter that matches no case exits 0. The summary line `test cases: 0 | ...` fails
    # the test instead, so a case that was renamed since the last build does not pass. A count
    # has no leading zero, so the expression matches the count 0 only.
    set(case_properties DEPENDS ${name}.build FAIL_REGULAR_EXPRESSION "test cases: +0")
    foreach(label IN LISTS arg_LABELS)
        list(APPEND case_properties LABELS ${label})
    endforeach()

    set(case_file "${CMAKE_CURRENT_BINARY_DIR}/${name}_cases.cmake")
    add_custom_command(TARGET ${name} POST_BUILD
        BYPRODUCTS "${case_file}"
        COMMAND "${CMAKE_COMMAND}"
            -D "TEST_EXECUTABLE=$<TARGET_FILE:${name}>"
            -D "TEST_WORKING_DIR=${CMAKE_CURRENT_BINARY_DIR}"
            -D "TEST_PREFIX=${name}/"
            -D "TEST_PROPERTIES=${case_properties}"
            -D "TEST_ADD_LABELS=1"
            -D "TEST_LIST=${name}_cases"
            -D "CTEST_FILE=${case_file}"
            -D "P341_DOCTEST_ADD_TESTS=${P341_DOCTEST_ADD_TESTS}"
            -P "${P341_ADD_TEST_CASES}"
        VERBATIM)

    # ctest reads the case file when it starts. A program that never built has no case file.
    set(include_file "${CMAKE_CURRENT_BINARY_DIR}/${name}_include.cmake")
    file(WRITE "${include_file}" "if(EXISTS \"${case_file}\")\n    include(\"${case_file}\")\nendif()\n")
    set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES "${include_file}")

    add_test(NAME ${name}.build
        COMMAND "${CMAKE_COMMAND}" --build "${CMAKE_BINARY_DIR}" --target ${name})
    set_tests_properties(${name}.build
        PROPERTIES RESOURCE_LOCK p341_build LABELS "${arg_LABELS};build")
endfunction()

p341_add_test_program(p341_tests SOURCES
    body_test.cpp bot_test.cpp draft_test.cpp draw2d_test.cpp effects_test.cpp gunner_test.cpp headless_test.cpp input_test.cpp map_test.cpp model_file_test.cpp move_test.cpp nav_test.cpp options_test.cpp overlay_test.cpp
    path_follower_test.cpp perception_test.cpp sample_test.cpp settings_test.cpp skill_use_test.cpp trace_test.cpp weapon_test.cpp world_test.cpp zoom_test.cpp)
# overlay_test.cpp types into the tuning panel, so it needs the headers of Dear ImGui. The library
# comes with p341_ui.
target_include_directories(p341_tests SYSTEM PRIVATE
    $<TARGET_PROPERTY:imgui,INTERFACE_INCLUDE_DIRECTORIES>)

# The crash log (decision 652). crash_child crashes on purpose, and crash_test.cmake checks its
# exit code and the [crash] block in its log file. The code of an unhandled exception is the
# one that crash_child raises. The mode `fault` is a real memory fault and also checks the first
# stack address. On Windows the handler names it by its signal or by its exception code, and the
# sanitizer of a build with P341_SANITIZE takes it before the handler, so the mode runs without
# the sanitizer only. The modes `trap`, a compiler trap, and `pipe`, a fault while nobody reads
# stderr, run on macOS only.
add_executable(crash_child crash_child.cpp)
target_link_libraries(crash_child PRIVATE p341_core)
p341_project_target(crash_child)
set(crash_code_signal "SIGSEGV")
set(crash_code_terminate "terminate")
set(crash_code_fault "(SIG(SEGV|BUS)|exception 0x00000000c0000005)")
set(crash_code_pipe "SIG(SEGV|BUS)")
set(crash_code_trap "SIGTRAP")
set(crash_code_exception "exception 0x00000000e0000341")
set(crash_modes signal terminate)
if(WIN32)
    list(APPEND crash_modes exception)
    if(NOT P341_SANITIZE)
        list(APPEND crash_modes fault)
    endif()
else()
    list(APPEND crash_modes fault trap pipe)
endif()
foreach(mode IN LISTS crash_modes)
    add_test(NAME crash_log_${mode}
        COMMAND "${CMAKE_COMMAND}"
            -D "CHILD=$<TARGET_FILE:crash_child>"
            -D "MODE=${mode}"
            -D "CODE=${crash_code_${mode}}"
            -D "LOG=${CMAKE_CURRENT_BINARY_DIR}/crash_log_${mode}.log"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/crash_test.cmake")
endforeach()

add_subdirectory(acceptance)
