#include "ui/debug_overlay.h"

#include <imgui.h>

namespace p341 {

void drawDebugOverlay(double frameMs, double tickMs) {
    if (ImGui::Begin("Debug", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("frame %.2f ms", frameMs);
        ImGui::Text("tick  %.3f ms", tickMs);
    }
    ImGui::End();
}

} // namespace p341
