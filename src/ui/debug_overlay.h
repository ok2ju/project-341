#pragma once

namespace p341 {

// Draws the debug overlay (F1) with Dear ImGui: the time of the last frame and of the last tick,
// in milliseconds. Call it between ImGui::NewFrame and ImGui::Render.
void drawDebugOverlay(double frameMs, double tickMs);

} // namespace p341
