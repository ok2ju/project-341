#pragma once

#include "sim/limits.h"
#include "sim/world_state.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>

namespace p341 {

// What the frame shows, computed from the last two states (ADR 7, step 4). No function here needs
// a window or OpenGL. Angles are degrees.

inline constexpr float kDefaultHorizontalFov = 100.0f; // at 16:9
// The near plane must stay inside the player box, or the view cuts into a surface that the player
// touches. The tightest side is the top of a crouched player, 4 units above the eye. At 3 the plane
// reaches 3.6 units up when the player looks up.
inline constexpr float kNearPlane = 3.0f;
inline constexpr float kFarPlane = 8192.0f; // the diagonal of arena01 is about 5200

struct Camera {
    glm::vec3 eye{0.0f};
    float yaw = 0.0f;
    float pitch = 0.0f;
};

struct PlayerBox {
    glm::vec3 mins{0.0f};
    glm::vec3 maxs{0.0f};
    uint8_t slot = kNone;
};

struct PlayerBoxes {
    std::array<PlayerBox, kMaxPlayers> boxes{}; // the first `count` are used, in slot order
    int count = 0;
};

// `previous` for alpha 0 and `current` for alpha 1.
glm::vec3 blendPosition(glm::vec3 previous, glm::vec3 current, float alpha);

// The camera at the eyes of `viewSlot`. The position is blended. `yaw` and `pitch` are the newest
// mouse input and are not: a blend would delay the mouse (ADR 7). `recoiledView` adds the
// `recoilOffset` of `current` to them, as for a shot, so a shot goes where the camera looks.
Camera viewCamera(const WorldState &previous, const WorldState &current, float alpha, int viewSlot,
                  float yaw, float pitch);

// The camera at the eyes of a watched player. The eye is blended as in `viewCamera`. The angles are
// those of the player with its recoil (`recoiledView`), and they are blended too: here no mouse
// waits for them. The yaw takes the shorter way.
Camera spectatorCamera(const WorldState &previous, const WorldState &current, float alpha,
                       int viewSlot);

// The blended box of every living player but `viewSlot`. A player that was not alive in `previous`
// stands at its current origin, because it did not move there from the old one.
PlayerBoxes playerBoxes(const WorldState &previous, const WorldState &current, float alpha,
                        int viewSlot);

// The vertical angle that `horizontalFov` gives at 16:9.
float verticalFov(float horizontalFov);

// From the Z-up world to the axes of OpenGL. No other code converts them (ADR 10, rule 5).
glm::mat4 viewMatrix(const Camera &camera);

// Every window shape keeps the vertical angle (PLAN 4). `width` and `height` are above 0.
glm::mat4 projectionMatrix(float horizontalFov, int width, int height);

} // namespace p341
