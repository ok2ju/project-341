# What the test programs share (ADR 13). It is empty for now: the neutral MatchConfig helper and
# the shared fixture maps come with the tickets that need them. A change here is shown in review
# as an item of its own (PLAN 11).

add_library(p341_test_support INTERFACE)
target_link_libraries(p341_test_support INTERFACE
    p341_core p341_map p341_sim p341_bots p341_render p341_audio p341_ui p341_app)

# Tests get the asset folder through this definition (ADR 12).
target_compile_definitions(p341_test_support INTERFACE
    "P341_ASSET_DIR=\"${PROJECT_SOURCE_DIR}/assets\"")
