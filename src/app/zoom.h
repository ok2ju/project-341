#pragma once

#include "sim/world_state.h"

namespace p341 {

// What the zoom of a weapon changes outside the simulation (PLAN 10). Angles are degrees.

// The horizontal field of view of the frame: `zoomFov` of the weapon in hand while `viewSlot` is
// zoomed, else `horizontalFov`. `MatchEnd` shows no zoom.
float zoomedFov(const WorldState &state, int viewSlot, float horizontalFov);

// The mouse sensitivity of the human: `sensitivity` times `zoomFov / horizontalFov` while
// `humanSlot` is zoomed, else `sensitivity`. `MatchEnd` has no zoom.
float zoomedSensitivity(const WorldState &state, int humanSlot, float sensitivity,
                        float horizontalFov);

} // namespace p341
