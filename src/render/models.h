#pragma once

#include "sim/character.h"
#include "sim/limits.h"
#include "sim/world_state.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>

namespace p341 {

// The players, built from boxes, and the weapon in hand (PLAN 10). Its model is in render/looks.h.
// No function here needs a window or OpenGL. Angles are degrees.

inline constexpr glm::vec3 kTeamColorA{0.25f, 0.55f, 1.0f}; // PLAN 10
inline constexpr glm::vec3 kTeamColorB{1.0f, 0.45f, 0.15f};

// `team` is a result of teamOf. The colour stays with the team when the sides swap.
constexpr glm::vec3 teamColor(int team) { return team == 0 ? kTeamColorA : kTeamColorB; }

struct BoxPart {
    glm::mat4 transform{1.0f}; // of the box from (0, 0, 0) to (1, 1, 1)
    glm::vec3 color{1.0f};
};

inline constexpr int kPartHead = 0;
inline constexpr int kPartTorso = 1;
inline constexpr int kPartLeftLeg = 2;
inline constexpr int kPartRightLeg = 3;
inline constexpr int kPlayerPartCount = 4;

inline constexpr float kTintShare = 0.4f;   // [tune], of the skill colour in a tinted colour
inline constexpr float kDetailShade = 0.5f; // [tune], brightness of a detail

struct PlayerModel {
    uint8_t slot = kNone;
    std::array<BoxPart, kPlayerPartCount> parts{};
    // The silhouette of the character, from `CharacterRow::model`. The first `detailCount` are
    // used. A player with no character has none.
    std::array<BoxPart, kMaxModelBoxes> details{};
    int detailCount = 0;
};

struct PlayerModels {
    std::array<PlayerModel, kMaxPlayers> models{}; // the first `count` are used, in slot order
    int count = 0;
};

inline constexpr float kLegSwingMax = 35.0f;      // [tune]
inline constexpr float kStrideFullSpeed = 320.0f; // units per second [tune]: full swing from here
// The ticks of two steps [tune]. At full speed a step is as long as kFootstepDistance.
inline constexpr int32_t kStrideTicks = 75;

// The angle of the left leg on this tick. The right leg has the negative. 0 at rest and in the air.
float legSwing(const WorldState &state, int slot);

// The colour of the model of `player`: the team colour, mixed with the colour of a skill while a
// timed effect of the kind Tint runs. The first one of gravity, shield, heal, reduction, speed and
// air counts, and after them the slow of a trigger.
glm::vec3 playerColor(int slot, const PlayerState &player);

// The model of every living player but `viewSlot`, in world coordinates. The place is blended as
// in playerBoxes. The stance, the yaw and the legs are those of `current`. The legs rest in
// MatchEnd, where the players stand still but keep their velocity. The head part is the head box of
// hitVolumes and does not turn (ADR 10, rule 3).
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

} // namespace p341
