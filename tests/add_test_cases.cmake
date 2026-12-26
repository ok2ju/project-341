# Runs after the link step of a test program (tests/CMakeLists.txt). It refuses a test case name
# that doctest's script cannot turn into one ctest test, then lets that script write one ctest test
# for each case.
#
# doctest's script splits the list of names on `;`, CMake does not split a list inside `[` and `]`,
# and `\` starts an escape there. `,` and `*` have a meaning in the doctest filter `--test-case=`.
# With such a name a ctest test runs no case, or the wrong ones. A case with an empty name gets no
# ctest test at all.

execute_process(
    COMMAND "${TEST_EXECUTABLE}" --list-test-cases
    OUTPUT_VARIABLE case_list
    RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "${TEST_EXECUTABLE} --list-test-cases failed: ${result}")
endif()

# Drop the lines that doctest prints around the names. What stays is "\n<name>" for each case.
string(REGEX REPLACE "(^|\n)(\\[doctest\\]|=====)[^\n]*" "" case_names "${case_list}")
if(case_names MATCHES "[^\n]*[][;,*\\][^\n]*")
    message(FATAL_ERROR
        "The test case name \"${CMAKE_MATCH_0}\" holds ';', ',', '*', '[', ']' or '\\'. "
        "Rename the test case.")
endif()
if(case_names MATCHES "\n\r?\n")
    message(FATAL_ERROR "A test case of ${TEST_EXECUTABLE} has an empty name. Name the test case.")
endif()

include("${P341_DOCTEST_ADD_TESTS}")
