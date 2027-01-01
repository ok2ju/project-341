# The eight modules of ADR 4, one static library each, and the executable.
#
# Module links follow the "May use" column and are PUBLIC. Third-party links follow the last column
# and are PRIVATE, so a third-party header reaches only the modules of its row (ADR 5). glm is
# PUBLIC, because the contracts of ADR 6 use glm types.

# Lint covers the code under src/ only: a locked test folder must not block the lint build.
if(P341_LINT)
    set(CMAKE_CXX_CLANG_TIDY "${P341_CLANG_TIDY}")
endif()

configure_file(core/names.h.in "${CMAKE_BINARY_DIR}/generated/core/names.h" @ONLY)

# p341_add_module(<module> <sources>...) adds the library p341_<module>. Its file is lib<module>.a.
function(p341_add_module module)
    add_library(p341_${module} STATIC ${ARGN})
    set_target_properties(p341_${module} PROPERTIES OUTPUT_NAME ${module})
    target_include_directories(p341_${module} PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
    p341_project_target(p341_${module})
endfunction()

p341_add_module(core
    core/config.cpp core/config.h core/crash.cpp core/crash.h core/log.cpp core/log.h core/pcg32.h)
target_include_directories(p341_core PUBLIC "${CMAKE_BINARY_DIR}/generated")
target_link_libraries(p341_core PUBLIC glm::glm PRIVATE tomlplusplus::tomlplusplus)

p341_add_module(map map/map.cpp map/map.h)
target_link_libraries(p341_map PUBLIC p341_core glm::glm)

p341_add_module(sim
    sim/character.cpp sim/character.h
    sim/draft.cpp sim/draft.h
    sim/move.cpp sim/move.h
    sim/projectile.cpp sim/projectile.h
    sim/skill.cpp sim/skill.h
    sim/trace.cpp sim/trace.h
    sim/weapon.cpp sim/weapon.h
    sim/world.cpp sim/world.h
    sim/game_event.h sim/limits.h sim/match_config.h
    sim/user_cmd.h sim/view.h sim/world_state.h)
target_link_libraries(p341_sim PUBLIC p341_core p341_map glm::glm)

p341_add_module(bots
    bots/bot.cpp bots/bot.h
    bots/bot_team.cpp bots/bot_team.h
    bots/gunner.cpp bots/gunner.h
    bots/nav_graph.cpp bots/nav_graph.h
    bots/nav_search.cpp
    bots/path_follower.cpp bots/path_follower.h
    bots/perception.cpp bots/perception.h
    bots/skill_use.cpp bots/skill_use.h)
target_link_libraries(p341_bots PUBLIC p341_core p341_map p341_sim glm::glm)

p341_add_module(render
    render/body.cpp render/body.h
    render/camera.cpp render/camera.h
    render/color.cpp render/color.h
    render/debug_lines.cpp render/debug_lines.h
    render/draw2d.cpp render/draw2d.h
    render/effects.cpp render/effects.h
    render/file.cpp render/file.h
    render/gl.cpp render/gl.h
    render/image.cpp render/image.h
    render/lighting.cpp render/lighting.h
    render/looks.cpp render/looks.h
    render/material.cpp render/material.h
    render/model_file.cpp render/model_file.h
    render/models.cpp render/models.h
    render/pose.cpp render/pose.h
    render/renderer.cpp render/renderer.h
    render/screenshot.cpp render/screenshot.h
    render/sky.cpp render/sky.h
    render/world_mesh.cpp render/world_mesh.h)
target_link_libraries(p341_render PUBLIC p341_core p341_map p341_sim glm::glm PRIVATE cgltf glad stb)

p341_add_module(audio
    audio/audio.cpp audio/audio.h
    audio/sounds.cpp audio/sounds.h)
target_link_libraries(p341_audio PUBLIC p341_core p341_map p341_sim glm::glm PRIVATE miniaudio)

p341_add_module(ui
    ui/debug_overlay.cpp ui/debug_overlay.h
    ui/hud.cpp ui/hud.h
    ui/menu_screen.cpp ui/menu_screen.h)
target_link_libraries(p341_ui
    PUBLIC p341_core p341_map p341_sim p341_render glm::glm
    PRIVATE imgui)

p341_add_module(app
    app/app.cpp app/app.h
    app/benchmark.cpp app/benchmark.h
    app/headless.cpp app/headless.h
    app/input.cpp app/input.h
    app/loop.cpp app/loop.h
    app/match.cpp app/match.h
    app/menu.cpp app/menu.h
    app/nav_lines.cpp app/nav_lines.h
    app/options.cpp app/options.h
    app/settings.cpp app/settings.h
    app/spectator.cpp app/spectator.h
    app/zoom.cpp app/zoom.h)
target_link_libraries(p341_app
    PUBLIC p341_core p341_map p341_sim p341_bots p341_render p341_audio p341_ui
    PRIVATE SDL3::SDL3-static imgui_backends)

add_executable(${P341_EXECUTABLE_NAME} app/main.cpp)
# main.cpp needs the SDL headers. p341_app links the library.
target_link_libraries(${P341_EXECUTABLE_NAME} PRIVATE p341_app SDL3::Headers)
set_target_properties(${P341_EXECUTABLE_NAME}
    PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
p341_project_target(${P341_EXECUTABLE_NAME})
# The icon of the Windows executable (decision 656). It is a target of its own, so that the
# resource compiler does not get the compiler options of project code.
if(WIN32)
    configure_file(app/icon.rc.in "${CMAKE_BINARY_DIR}/generated/icon.rc" @ONLY)
    add_library(p341_icon OBJECT "${CMAKE_BINARY_DIR}/generated/icon.rc")
    target_sources(${P341_EXECUTABLE_NAME} PRIVATE $<TARGET_OBJECTS:p341_icon>)
endif()
