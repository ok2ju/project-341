#pragma once

#include "sim/match_config.h"

#include <glm/glm.hpp>

namespace p341 {

// The debug overlay (F1) and its panels, with Dear ImGui. Call each draw function between
// ImGui::NewFrame and ImGui::Render. They are part of every build (PLAN 6).

// The time of the last frame and of the last tick in milliseconds, and the switch of the speed
// meter.
void drawDebugOverlay(double frameMs, double tickMs, bool &speedMeterOn);

// One control for each movement constant. Returns true when the player changed a value of `tuning`.
bool drawMoveTuningPanel(MoveTuning &tuning);

// Shows the speed under the crosshair. It needs no open overlay, because that releases the mouse.
void drawSpeedMeter(float speed);

// The value of the speed meter: the length of the velocity along the ground.
float horizontalSpeed(glm::vec3 velocity);

} // namespace p341
