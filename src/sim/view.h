#pragma once

#include "sim/world_state.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>

namespace p341 {

// The view of a player (PLAN 5). Angles are degrees. Yaw 0 faces +X and rises counter-clockwise.
// Positive pitch looks up.

inline constexpr float kEyeHeight = 26.0f; // above the origin, standing
inline constexpr float kCrouchEyeHeight = 12.0f;
inline constexpr float kMaxPitch = 89.0f; // up and down

struct ViewAngles { // degrees
    float yaw;
    float pitch;
};

constexpr float eyeHeight(bool crouched) { return crouched ? kCrouchEyeHeight : kEyeHeight; }

// Where a shot goes before its spread, and where the camera looks (PLAN 8 "Recoil"): `view` plus
// the recoil of the player. The yaw is not wrapped.
inline ViewAngles recoiledView(ViewAngles view, RecoilOffset recoil) {
    return {
        .yaw = view.yaw + recoil.yaw,
        .pitch = std::clamp(view.pitch + recoil.pitch, -kMaxPitch, kMaxPitch),
    };
}

inline glm::vec3 viewForward(float yaw, float pitch) {
    const float y = glm::radians(yaw);
    const float p = glm::radians(pitch);
    return {std::cos(p) * std::cos(y), std::cos(p) * std::sin(y), std::sin(p)};
}

inline glm::vec3 viewRight(float yaw) {
    const float y = glm::radians(yaw);
    return {std::sin(y), -std::cos(y), 0.0f};
}

} // namespace p341
