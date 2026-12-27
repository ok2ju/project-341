#include <doctest/doctest.h>

#include "sim/match_config.h"
#include "ui/debug_overlay.h"

#include <imgui.h>
#include <imgui_internal.h>

#include <vector>

using namespace p341;

namespace {

// Dear ImGui with no window and no backend.
class HeadlessImGui {
  public:
    HeadlessImGui() {
        ImGui::CreateContext();
        ImGuiIO &io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = {1280.0f, 720.0f};
        io.DeltaTime = 0.016f;
        unsigned char *pixels = nullptr;
        int width = 0;
        int height = 0;
        io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height); // builds the font
    }
    HeadlessImGui(const HeadlessImGui &) = delete;
    HeadlessImGui &operator=(const HeadlessImGui &) = delete;
    ~HeadlessImGui() { ImGui::DestroyContext(); }
};

// One frame with the panel. Returns what the panel returned.
bool panelFrame(MoveTuning &tuning) {
    ImGui::NewFrame();
    const bool changed = drawMoveTuningPanel(tuning);
    ImGui::Render();
    return changed;
}

// Activates the control with this label, as a click does. A value field opens for typing.
void activate(const char *label) {
    ImGuiWindow *panel = ImGui::FindWindowByName("Movement");
    REQUIRE(panel != nullptr);
    ImGui::ActivateItemByID(panel->GetID(label));
    ImGui::GetCurrentContext()->NavNextActivateFlags = ImGuiActivateFlags_PreferInput;
}

// Types `text` into the field with this label and presses Enter. Returns true when the panel
// reported a change in one of the frames.
bool typeValue(MoveTuning &tuning, const char *label, const char *text) {
    ImGuiIO &io = ImGui::GetIO();
    bool changed = panelFrame(tuning); // the window exists from here on
    activate(label);
    changed |= panelFrame(tuning);
    REQUIRE(ImGui::GetIO().WantTextInput == false); // it is set at the start of the next frame
    io.AddInputCharactersUTF8(text);                // replaces the old text, which is selected
    changed |= panelFrame(tuning);
    CHECK(ImGui::GetIO().WantTextInput); // the field is open
    io.AddKeyEvent(ImGuiKey_Enter, true);
    changed |= panelFrame(tuning);
    io.AddKeyEvent(ImGuiKey_Enter, false);
    changed |= panelFrame(tuning);
    return changed;
}

struct Row {
    const char *label;
    float MoveTuning::*field;
};

// Every number of PLAN 6, by its label in the panel.
const std::vector<Row> kRows = {
    {"gravity", &MoveTuning::gravity},
    {"max speed", &MoveTuning::maxSpeed},
    {"crouch factor", &MoveTuning::crouchSpeedFactor},
    {"walk factor", &MoveTuning::walkSpeedFactor},
    {"ground acceleration", &MoveTuning::groundAccel},
    {"air acceleration", &MoveTuning::airAccel},
    {"friction", &MoveTuning::friction},
    {"stop speed", &MoveTuning::stopSpeed},
    {"jump velocity", &MoveTuning::jumpVelocity},
    {"step height", &MoveTuning::stepHeight},
    {"min walk normal Z", &MoveTuning::minWalkNormalZ},
    {"overclip", &MoveTuning::overclip},
    {"pm_aircontrol", &MoveTuning::airControl},
};

// Every number of `tuning` but `except` has its default value.
void checkDefaults(const MoveTuning &tuning, float MoveTuning::*except) {
    for (const Row &row : kRows) {
        if (row.field != except) {
            CAPTURE(row.label);
            CHECK(tuning.*row.field == MoveTuning{}.*row.field);
        }
    }
}

} // namespace

TEST_CASE("tuning panel: each field changes its own value and nothing else") {
    for (const Row &row : kRows) {
        const char *const edited = row.label;
        CAPTURE(edited);
        const HeadlessImGui imgui;
        MoveTuning tuning;

        // 1 is inside the range of every row. Rows with the default 1 get another value.
        const bool isOne = tuning.*row.field == 1.0f;
        CHECK(typeValue(tuning, row.label, isOne ? "2" : "1"));

        CHECK(tuning.*row.field == (isOne ? 2.0f : 1.0f));
        CHECK_FALSE(tuning.autoHop);
        checkDefaults(tuning, row.field);
    }
}

TEST_CASE("tuning panel: the checkbox switches pm_autohop only") {
    const HeadlessImGui imgui;
    MoveTuning tuning;
    CHECK_FALSE(panelFrame(tuning));

    activate("pm_autohop");
    CHECK(panelFrame(tuning));

    CHECK(tuning.autoHop);
    checkDefaults(tuning, nullptr);
}

TEST_CASE("tuning panel: a typed value that is out of range or no number never gets through") {
    const HeadlessImGui imgui;
    MoveTuning tuning;

    CHECK_FALSE(typeValue(tuning, "gravity", "nan"));
    checkDefaults(tuning, nullptr);

    CHECK(typeValue(tuning, "gravity", "0")); // the jump pad formula divides by gravity
    CHECK(tuning.gravity > 0.0f);
    checkDefaults(tuning, &MoveTuning::gravity);
}
