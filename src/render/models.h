#pragma once

#include "render/model_file.h"
#include "sim/limits.h"
#include "sim/world_state.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>

namespace p341 {

// Where the players are drawn and in which colour, and the weapon in hand (PLAN 10). The body of a
// player and its clips are in render/body.h, and the model of a weapon is in render/looks.h.
// No function here needs a window or OpenGL. Angles are degrees.

inline constexpr glm::vec3 kTeamColorA{0.25f, 0.55f, 1.0f}; // PLAN 10
inline constexpr glm::vec3 kTeamColorB{1.0f, 0.45f, 0.15f};

// `team` is a result of teamOf. The colour stays with the team when the sides swap.
constexpr glm::vec3 teamColor(int team) { return team == 0 ? kTeamColorA : kTeamColorB; }

inline constexpr float kTintShare = 0.4f; // [tune], of the skill colour in a tinted colour

struct PlayerModel {
    uint8_t slot = kNone;
    glm::mat4 transform{1.0f}; // from the model to the world: the blended origin, then the yaw
    glm::vec3 color{1.0f};     // playerColor
};

struct PlayerModels {
    std::array<PlayerModel, kMaxPlayers> models{}; // the first `count` are used, in slot order
    int count = 0;
};

// The colour of the model of `player`: the team colour, mixed with the colour of a skill while a
// timed effect of the kind Tint runs. The first one of gravity, shield, heal, reduction, speed and
// air counts, and after them the slow of a trigger.
glm::vec3 playerColor(int slot, const PlayerState &player);

// The model of every living player but `viewSlot`, in world coordinates. The place is blended as
// in playerBoxes, and the yaw is that of `current`.
PlayerModels playerModels(const WorldState &previous, const WorldState &current, float alpha,
                          int viewSlot);

// The ID of the weapon that the view of `viewSlot` shows. During a switch it is still the old one.
// kNone when the player is dead or not active.
uint8_t weaponInView(const WorldState &current, int viewSlot);

// The colour of a material of the weapon in the hand of `player`: `baseColor`, mixed with the
// colour of a running tint by kTintShare, as in playerColor, because the player does not see its
// own model. `baseColor` and the result are linear. The mix is made in sRGB. With no tint the
// result is `baseColor`.
glm::vec3 weaponColor(glm::vec3 baseColor, const PlayerState &player);

// The linear colour of a material of the body of `player`. kTeamMaterial of render/body.h has
// playerColor times the brightness of `baseColor`. Every other material has weaponColor.
glm::vec3 bodyColor(const ModelMaterial &material, int slot, const PlayerState &player);

// The linear colour of a material of the body or of an attachment of `player`. kAccentMaterial of
// render/body.h has `accent` (sRGB), tinted as weaponColor does it. Every other material has
// bodyColor.
glm::vec3 lookColor(const ModelMaterial &material, glm::vec3 accent, int slot,
                    const PlayerState &player);

} // namespace p341
