# What the test programs share (ADR 13): the fixture maps in maps/ and the neutral MatchConfig of
# neutral_config.h, included as "support/neutral_config.h". A change here is shown in review as an
# item of its own (PLAN 11).

add_library(p341_test_support INTERFACE)
target_link_libraries(p341_test_support INTERFACE
    p341_core p341_map p341_sim p341_bots p341_render p341_audio p341_ui p341_app)
# The T18 test reads assets/maps/arena01.rules.toml with toml++ (PLAN 7, decision 193).
target_link_libraries(p341_test_support INTERFACE tomlplusplus::tomlplusplus)
target_include_directories(p341_test_support INTERFACE "${PROJECT_SOURCE_DIR}/tests")

# Tests get the asset folder (ADR 12) and the folder of the shared fixture maps through these
# definitions.
target_compile_definitions(p341_test_support INTERFACE
    "P341_ASSET_DIR=\"${PROJECT_SOURCE_DIR}/assets\""
    "P341_SUPPORT_MAP_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/maps\"")
