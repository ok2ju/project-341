#include "ui/debug_overlay.h"

#include <imgui.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>

namespace p341 {

namespace {

// One row of the tuning panel. The range keeps out the values that break a formula, such as a
// gravity of 0 at a jump pad (PLAN 7).
struct TuningRow {
    const char *label;
    float MoveTuning::*field;
    float min;
    float max;
};

constexpr TuningRow kTuningRows[] = {
    {.label = "gravity", .field = &MoveTuning::gravity, .min = 1.0f, .max = 4000.0f},
    {.label = "max speed", .field = &MoveTuning::maxSpeed, .min = 0.0f, .max = 2000.0f},
    {.label = "crouch factor", .field = &MoveTuning::crouchSpeedFactor, .min = 0.0f, .max = 1.0f},
    {.label = "walk factor", .field = &MoveTuning::walkSpeedFactor, .min = 0.0f, .max = 1.0f},
    {.label = "ground acceleration", .field = &MoveTuning::groundAccel, .min = 0.0f, .max = 50.0f},
    {.label = "air acceleration", .field = &MoveTuning::airAccel, .min = 0.0f, .max = 20.0f},
    {.label = "friction", .field = &MoveTuning::friction, .min = 0.0f, .max = 50.0f},
    {.label = "stop speed", .field = &MoveTuning::stopSpeed, .min = 0.0f, .max = 1000.0f},
    {.label = "jump velocity", .field = &MoveTuning::jumpVelocity, .min = 0.0f, .max = 2000.0f},
    {.label = "step height", .field = &MoveTuning::stepHeight, .min = 0.0f, .max = 64.0f},
    {.label = "min walk normal Z", .field = &MoveTuning::minWalkNormalZ, .min = 0.1f, .max = 1.0f},
    {.label = "overclip", .field = &MoveTuning::overclip, .min = 1.0f, .max = 1.1f},
    {.label = "pm_aircontrol", .field = &MoveTuning::airControl, .min = 0.0f, .max = 1000.0f},
};

constexpr float kDragPixels = 1000.0f; // a mouse drag of this length crosses the range of a row

// The places of the windows when they open first, in pixels.
constexpr ImVec2 kOverlayPosition{16.0f, 16.0f};
constexpr ImVec2 kPanelPosition{16.0f, 128.0f};
constexpr float kMeterHeight = 0.6f; // of the display, from the top
constexpr float kMeterPadding = 4.0f;
constexpr ImU32 kMeterBackground = IM_COL32(0, 0, 0, 160);
constexpr ImVec2 kFpsPosition{16.0f, 2.0f}; // over the debug overlay. The HUD has nothing there

constexpr std::size_t kMaxMeterText = 16;
using MeterText = std::array<char, kMaxMeterText>;

// White text on a dark rectangle, under the panels.
void drawMeter(ImVec2 position, const MeterText &text) {
    const ImVec2 size = ImGui::CalcTextSize(text.data());
    ImDrawList *drawList = ImGui::GetBackgroundDrawList();
    drawList->AddRectFilled(
        {position.x - kMeterPadding, position.y - kMeterPadding},
        {position.x + size.x + kMeterPadding, position.y + size.y + kMeterPadding},
        kMeterBackground);
    drawList->AddText(position, IM_COL32_WHITE, text.data());
}

} // namespace

void drawDebugOverlay(double frameMs, double tickMs, bool &speedMeterOn, bool &navLinesOn) {
    ImGui::SetNextWindowPos(kOverlayPosition, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Debug", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("frame %.2f ms", frameMs);
        ImGui::Text("tick  %.3f ms", tickMs);
        ImGui::Checkbox("speed meter", &speedMeterOn);
        ImGui::Checkbox("navigation graph", &navLinesOn);
    }
    ImGui::End();
}

bool drawMoveTuningPanel(MoveTuning &tuning) {
    bool changed = false;
    ImGui::SetNextWindowPos(kPanelPosition, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Movement", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        for (const TuningRow &row : kTuningRows) {
            // The clamp also covers a value that is typed in, but it lets `nan` through.
            const float step = (row.max - row.min) / kDragPixels;
            float value = tuning.*row.field;
            if (ImGui::DragFloat(row.label, &value, step, row.min, row.max, "%.3f",
                                 ImGuiSliderFlags_AlwaysClamp) &&
                std::isfinite(value)) {
                tuning.*row.field = value;
                changed = true;
            }
        }
        changed |= ImGui::Checkbox("pm_autohop", &tuning.autoHop);
    }
    ImGui::End();
    return changed;
}

void drawSpeedMeter(float speed) {
    MeterText text{};
    std::snprintf(text.data(), text.size(), "%.0f", static_cast<double>(speed));
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const float left = (display.x - ImGui::CalcTextSize(text.data()).x) / 2.0f;
    drawMeter({left, display.y * kMeterHeight}, text);
}

void drawFps() {
    MeterText text{};
    std::snprintf(text.data(), text.size(), "%.0f FPS",
                  static_cast<double>(ImGui::GetIO().Framerate));
    drawMeter(kFpsPosition, text);
}

float horizontalSpeed(glm::vec3 velocity) { return glm::length(glm::vec2(velocity.x, velocity.y)); }

} // namespace p341
