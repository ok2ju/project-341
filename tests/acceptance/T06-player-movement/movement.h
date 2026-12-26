#pragma once

// Helpers for the tests of T06: load a world, place slot 0 through restoreState, send commands and
// read the state and the events. Every test moves slot 0. Slot 5 stands on its spawn point.

#include <doctest/doctest.h>

#include "map/map.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "fixture_maps.h"

#include <glm/glm.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>

namespace movement {

// The tolerances of plan.md.
inline constexpr float kPositionTolerance = 0.1f;
inline constexpr float kSpeedTolerance = 0.01f;

inline constexpr std::uint16_t kCrouchAndWalk = p341::kButtonCrouch | p341::kButtonWalk;

// The spawn point of slot 0 on flat.map and on every inline map.
inline constexpr glm::vec3 kStart(-512.0f, 0.0f, 24.0f);

using Commands = std::array<p341::UserCmd, p341::kMaxPlayers>;

inline bool isNear(float value, float target, float tolerance) {
    return std::abs(value - target) <= tolerance;
}

inline float horizontal(glm::vec3 v) { return glm::length(glm::vec2(v.x, v.y)); }

// --- The world -----------------------------------------------------------------------------------

// `map` must outlive `world`.
inline void loadWorld(p341::World &world, const p341::MapData &map, const p341::MatchConfig &config,
                      std::uint64_t seed = 1) {
    const p341::LoadResult result = world.load(map, config, seed);
    INFO(result.message);
    REQUIRE(result.ok);
}

inline const p341::PlayerState &playerOf(const p341::World &world, int slot = 0) {
    return world.state().players[static_cast<std::size_t>(slot)];
}

inline float speedOf(const p341::World &world) { return horizontal(playerOf(world).velocity); }

inline std::string text(const p341::PlayerState &state) {
    return "origin " + vec(state.origin) + ", velocity " + vec(state.velocity) +
           (state.grounded ? ", grounded" : ", airborne") + (state.crouched ? ", crouched" : "");
}

// A player at rest on a floor of height `floorZ` has its origin 24 above it (PLAN 5).
inline bool isOnFloor(const p341::PlayerState &state, float floorZ) {
    const float rest = floorZ - p341::kPlayerMins.z;
    return state.grounded && state.origin.z >= rest && state.origin.z <= rest + kPositionTolerance;
}

// Puts slot 0 at `origin` with `velocity`, standing, with no button held in the last command.
inline void place(p341::World &world, glm::vec3 origin, glm::vec3 velocity, bool grounded) {
    p341::WorldState state = world.state();
    p341::PlayerState &slot0 = state.players[0];
    slot0.origin = origin;
    slot0.velocity = velocity;
    slot0.grounded = grounded;
    slot0.crouched = false;
    slot0.onJumpPad = false;
    slot0.footstepDistance = 0.0f;
    slot0.lastButtons = 0;
    world.restoreState(state);
}

// `origin` is 24 above a floor.
inline void placeOnGround(p341::World &world, glm::vec3 origin, glm::vec3 velocity = {}) {
    place(world, origin, velocity, true);
}

inline void placeInAir(p341::World &world, glm::vec3 origin, glm::vec3 velocity = {}) {
    place(world, origin, velocity, false);
}

// --- Commands ------------------------------------------------------------------------------------

inline p341::UserCmd idleCmd() { return p341::UserCmd{}; }

inline p341::UserCmd moveCmd(float yaw, float forward, float right, std::uint16_t buttons = 0) {
    p341::UserCmd cmd{};
    cmd.yaw = yaw;
    cmd.forward = forward;
    cmd.right = right;
    cmd.buttons = buttons;
    return cmd;
}

// Full forward along `yaw`.
inline p341::UserCmd forwardCmd(float yaw = 0.0f, std::uint16_t buttons = 0) {
    return moveCmd(yaw, 1.0f, 0.0f, buttons);
}

// Buttons only.
inline p341::UserCmd buttonCmd(std::uint16_t buttons) { return moveCmd(0.0f, 0.0f, 0.0f, buttons); }

// One tick. Slot 0 gets `cmd` and every other slot an empty command.
inline void advance(p341::World &world, const p341::UserCmd &cmd) {
    Commands cmds{};
    cmds[0] = cmd;
    world.tick(cmds);
}

// --- Events --------------------------------------------------------------------------------------

// The events of `type` that the last tick emitted for `slot`.
inline int eventCount(const p341::World &world, p341::EventType type, int slot = 0) {
    int count = 0;
    for (const p341::GameEvent &event : world.events()) {
        if (event.type == type && event.player == slot) {
            ++count;
        }
    }
    return count;
}

} // namespace movement
