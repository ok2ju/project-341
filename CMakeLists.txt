cmake_minimum_required(VERSION 3.26)

# The macOS build is arm64 only (decision 654). Both lines must come before project(). FORCE: a
# build tree from before these lines holds an empty cache entry.
# The oldest macOS is 26.0: `std::from_chars` for a double (src/map/map.cpp) is in the system
# library from macOS 26.0 on, and the compiler refuses an older target.
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "The architecture of the macOS build" FORCE)
set(CMAKE_OSX_DEPLOYMENT_TARGET "26.0" CACHE STRING "The oldest macOS that runs the game" FORCE)

# The version of the game. This is its only definition (decision 653): the code reads it from
# "core/names.h", and tools/check_tag.py compares a release tag with this line.
project(project-341 VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# The names of PLAN 1. This is their only definition. Code reads them from the generated header
# "core/names.h" (src/core/names.h.in).
# The display name is no cache entry: a cached value would survive an edit of this line.
# `-DP341_DISPLAY_NAME=...` on the command line still replaces it for one build tree.
if(NOT DEFINED P341_DISPLAY_NAME)
    set(P341_DISPLAY_NAME "Project 341")
endif()
set(P341_EXECUTABLE_NAME "project341")
set(P341_SETTINGS_ORG "${PROJECT_NAME}")
set(P341_SETTINGS_APP "${PROJECT_NAME}")
# The identifier of the macOS app (decision 656).
set(P341_BUNDLE_ID "io.github.ok2ju.${PROJECT_NAME}")

option(P341_SANITIZE "Build project code with AddressSanitizer and UBSan" OFF)
option(P341_LINT "Run clang-tidy on the code under src/" OFF)

# clang-format and clang-tidy come from one LLVM major version, installed with Homebrew (PLAN 2).
set(P341_LLVM_BIN "/opt/homebrew/opt/llvm@23/bin")
find_program(P341_CLANG_FORMAT clang-format PATHS "${P341_LLVM_BIN}" NO_DEFAULT_PATH)
find_program(P341_CLANG_TIDY clang-tidy PATHS "${P341_LLVM_BIN}" NO_DEFAULT_PATH)
if(P341_LINT AND NOT P341_CLANG_TIDY)
    message(FATAL_ERROR "P341_LINT needs clang-tidy in ${P341_LLVM_BIN}. See docs/BUILDING.md.")
endif()

# AddressSanitizer of MSVC does not work with the run-time checks of /RTC1, a CMake default.
if(MSVC AND P341_SANITIZE)
    string(REPLACE "/RTC1" "" CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
    string(REPLACE "/RTC1" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
endif()

# Gives a target of project code its warnings and its sanitizers (PLAN 11). Third-party targets
# never call this. clang-tidy is switched on in src/CMakeLists.txt.
function(p341_project_target target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX)
    else()
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wdouble-promotion -Werror)
    endif()
    if(P341_SANITIZE)
        if(MSVC)
            target_compile_options(${target} PRIVATE /fsanitize=address)
        else()
            set(sanitizer_flags
                -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
            target_compile_options(${target} PRIVATE ${sanitizer_flags})
            target_link_options(${target} PRIVATE ${sanitizer_flags})
        endif()
    endif()
endfunction()

# The MSVC runtime is linked statically, so the game needs no runtime DLL (PLAN 2). This holds for
# every target, also the third-party libraries: one program cannot mix two runtimes.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Release builds carry debug information, so the stack addresses of a crash log can be decoded
# from the PDB or the dSYM that CI keeps (decision 652). The optimisation flags do not change.
if(MSVC)
    set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "ProgramDatabase")
    # /DEBUG alone switches /OPT:REF and /OPT:ICF off, which a release link has by default.
    string(APPEND CMAKE_EXE_LINKER_FLAGS_RELEASE " /DEBUG /OPT:REF /OPT:ICF")
else()
    string(APPEND CMAKE_C_FLAGS_RELEASE " -g")
    string(APPEND CMAKE_CXX_FLAGS_RELEASE " -g")
endif()

add_subdirectory(third_party)
add_subdirectory(src)

enable_testing()
add_subdirectory(tests)

# Module borders and banned headers (PLAN 11, ADR 5). The script reads every source file under
# src/.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME check_includes
    COMMAND "${Python3_EXECUTABLE}" tools/check_includes.py src
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
# check_includes passes when the script finds nothing. This test runs the rules on lines that must
# be findings and on every module pair of ADR 4, and the whole script on a small tree that must
# give exit 1.
add_test(NAME check_includes_self_test
    COMMAND "${Python3_EXECUTABLE}" tools/check_includes.py --self-test
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

# Every build copies assets/ next to the executable, where the game loads it from (ADR 12).
add_custom_target(p341_assets ALL
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${PROJECT_SOURCE_DIR}/assets" "${CMAKE_BINARY_DIR}/assets"
    COMMENT "Copying assets/"
    VERBATIM)
add_dependencies(${P341_EXECUTABLE_NAME} p341_assets)

# The files of a release zip: the executable with assets/ beside it, the player README.md and the
# licence list. CI stages them with
# `cmake --install build/release --prefix <folder> --component game`. The component keeps the
# install rules of the third-party projects out of the zip. assets/icons holds the icon files of
# the executable and of the macOS app, which the game does not load.
install(TARGETS ${P341_EXECUTABLE_NAME} RUNTIME DESTINATION . COMPONENT game)
install(DIRECTORY assets DESTINATION . COMPONENT game
    PATTERN ".gitkeep" EXCLUDE PATTERN "icons" EXCLUDE)
install(FILES README.md THIRD_PARTY.md DESTINATION . COMPONENT game)

# The PDB of the Windows executable, which decodes the addresses of a crash log (decision 652).
if(MSVC)
    install(FILES "$<TARGET_PDB_FILE:${P341_EXECUTABLE_NAME}>" DESTINATION . COMPONENT symbols)
endif()

# The macOS app (decision 656): `cmake --install build/release --prefix <folder> --component app`.
# The target is no MACOSX_BUNDLE, so that build/<preset>/<executable> stays the program of every
# command. SDL_GetBasePath returns Contents/Resources inside an app, so assets/ goes there.
if(APPLE)
    set(p341_app_contents "${P341_DISPLAY_NAME}.app/Contents")
    configure_file(src/app/Info.plist.in "${CMAKE_BINARY_DIR}/generated/Info.plist" @ONLY)
    install(TARGETS ${P341_EXECUTABLE_NAME}
        RUNTIME DESTINATION "${p341_app_contents}/MacOS" COMPONENT app)
    install(DIRECTORY assets DESTINATION "${p341_app_contents}/Resources" COMPONENT app
        PATTERN ".gitkeep" EXCLUDE PATTERN "icons" EXCLUDE)
    install(FILES assets/icons/icon.icns
        DESTINATION "${p341_app_contents}/Resources" COMPONENT app)
    install(FILES "${CMAKE_BINARY_DIR}/generated/Info.plist"
        DESTINATION "${p341_app_contents}" COMPONENT app)
    install(FILES README.md THIRD_PARTY.md DESTINATION . COMPONENT app)
endif()

# Formatting (PLAN 11): `format` rewrites the project code, `format-check` fails on any
# difference. Both exist on macOS only, where clang-format is the Homebrew LLVM above.
if(P341_CLANG_FORMAT)
    file(GLOB_RECURSE p341_format_files CONFIGURE_DEPENDS
        "${PROJECT_SOURCE_DIR}/src/*.h" "${PROJECT_SOURCE_DIR}/src/*.cpp"
        "${PROJECT_SOURCE_DIR}/tests/*.h" "${PROJECT_SOURCE_DIR}/tests/*.cpp")
    add_custom_target(format
        COMMAND "${P341_CLANG_FORMAT}" -i ${p341_format_files}
        COMMENT "clang-format: rewriting the project code"
        VERBATIM)
    add_custom_target(format-check
        COMMAND "${P341_CLANG_FORMAT}" --dry-run --Werror ${p341_format_files}
        COMMENT "clang-format: checking the project code"
        VERBATIM)
endif()
