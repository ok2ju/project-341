# Every dependency of PLAN 2, pinned to a release tag or a commit. docs/DECISIONS.md records each
# pin and the document that names its build steps. Third-party code is built as static libraries
# with warnings off, and its headers are SYSTEM headers, so the warnings of project code do not
# apply to them.

include(FetchContent)

if(MSVC)
    set(P341_NO_WARNINGS /w)
else()
    set(P341_NO_WARNINGS -w)
endif()

FetchContent_Declare(sdl3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-3.4.22
    GIT_SHALLOW TRUE
    SYSTEM)

FetchContent_Declare(glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 1.0.3
    GIT_SHALLOW TRUE
    SYSTEM)

FetchContent_Declare(tomlplusplus
    GIT_REPOSITORY https://github.com/marzer/tomlplusplus.git
    GIT_TAG v3.5.2
    GIT_SHALLOW TRUE
    SYSTEM)

FetchContent_Declare(doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG v2.5.3
    GIT_SHALLOW TRUE
    SYSTEM)

# Dear ImGui and stb have no CMakeLists.txt. The targets are below.
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.93.1
    GIT_SHALLOW TRUE)

# stb has no release tags, so the pin is a commit. A commit allows no shallow clone.
FetchContent_Declare(stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG 21866938dc8288aec83f31bb02e655a0d3847cd7)

# miniaudio's CMakeLists.txt searches the machine for SDL2 and other libraries, and its result
# depends on what it finds. Its README asks only for miniaudio.c, so the target is below.
# SOURCE_SUBDIR names a folder that does not exist: FetchContent then gets the sources and adds
# no project (`cmake --help-module FetchContent`).
FetchContent_Declare(miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG 0.11.26
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR sources-only)

# cgltf has no CMakeLists.txt. The target is below.
FetchContent_Declare(cgltf
    GIT_REPOSITORY https://github.com/jkuhlmann/cgltf.git
    GIT_TAG v1.15
    GIT_SHALLOW TRUE)

# SDL: the static library only (SDL docs/README-cmake.md).
set(SDL_SHARED OFF)
set(SDL_STATIC ON)
set(SDL_TEST_LIBRARY OFF)

# glm: header-only (the target glm::glm is then an INTERFACE library).
set(GLM_BUILD_LIBRARY OFF)
# doctest declares std::ostream itself by default. MSVC then cannot print a std::string or a
# std::string_view in a check of a test file that includes no stream header. With this option
# doctest includes the standard headers (doctest doc/markdown/configuration.md).
set(DOCTEST_USE_STD_HEADERS ON)

FetchContent_MakeAvailable(sdl3 glm tomlplusplus doctest imgui stb miniaudio cgltf)

target_compile_options(SDL3-static PRIVATE ${P341_NO_WARNINGS})
# SDL sets /W3 on its target itself (SDL cmake/sdlcompilers.cmake). /w after it still wins, but cl
# then prints the command line warning D9025 for every file. So the /W3 of SDL is taken out.
if(MSVC)
    get_target_property(p341_sdl_options SDL3-static COMPILE_OPTIONS)
    list(FILTER p341_sdl_options EXCLUDE REGEX "/W3")
    set_target_properties(SDL3-static PROPERTIES COMPILE_OPTIONS "${p341_sdl_options}")
endif()
target_compile_options(doctest_with_main PRIVATE ${P341_NO_WARNINGS})
# MSVC does not link objects built with and without AddressSanitizer when both use std::string or
# std::vector (LNK2038, annotate_string). doctest_with_main is C++ and part of every test program,
# so it gets the sanitizer as well.
if(MSVC AND P341_SANITIZE)
    target_compile_options(doctest_with_main PRIVATE /fsanitize=address)
endif()

# Dear ImGui: the files of its root folder (imgui docs/README.md).
add_library(imgui STATIC
    "${imgui_SOURCE_DIR}/imgui.cpp"
    "${imgui_SOURCE_DIR}/imgui_demo.cpp"
    "${imgui_SOURCE_DIR}/imgui_draw.cpp"
    "${imgui_SOURCE_DIR}/imgui_tables.cpp"
    "${imgui_SOURCE_DIR}/imgui_widgets.cpp")
target_include_directories(imgui SYSTEM PUBLIC "${imgui_SOURCE_DIR}")
target_compile_options(imgui PRIVATE ${P341_NO_WARNINGS})

# The Dear ImGui backends for SDL3 and OpenGL 3 (imgui examples/example_sdl3_opengl3). The OpenGL
# backend holds its own loader, so it does not need glad.
add_library(imgui_backends STATIC
    "${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp")
target_include_directories(imgui_backends SYSTEM PUBLIC "${imgui_SOURCE_DIR}/backends")
target_link_libraries(imgui_backends PUBLIC imgui PRIVATE SDL3::SDL3-static)
target_compile_options(imgui_backends PRIVATE ${P341_NO_WARNINGS})

# miniaudio: one C file (miniaudio README.md).
add_library(miniaudio STATIC "${miniaudio_SOURCE_DIR}/miniaudio.c")
target_include_directories(miniaudio SYSTEM PUBLIC "${miniaudio_SOURCE_DIR}")
target_compile_options(miniaudio PRIVATE ${P341_NO_WARNINGS})

# stb_truetype, stb_image_write and stb_image: stb_impl.c holds the three implementations.
add_library(stb STATIC stb_impl.c)
target_include_directories(stb SYSTEM PUBLIC "${stb_SOURCE_DIR}")
target_compile_options(stb PRIVATE ${P341_NO_WARNINGS})

# cgltf: one header (cgltf README.md). cgltf_impl.c holds its implementation.
add_library(cgltf STATIC cgltf_impl.c)
target_include_directories(cgltf SYSTEM PUBLIC "${cgltf_SOURCE_DIR}")
target_compile_options(cgltf PRIVATE ${P341_NO_WARNINGS})

# glad: generated files, committed (PLAN 2). docs/DECISIONS.md records the generator command.
add_library(glad STATIC glad/src/gl.c)
target_include_directories(glad SYSTEM PUBLIC glad/include)
target_compile_options(glad PRIVATE ${P341_NO_WARNINGS})
