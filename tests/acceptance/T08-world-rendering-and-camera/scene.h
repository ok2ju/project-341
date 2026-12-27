#pragma once

// Helpers for the tests of T08: load a world, change a state through restoreState, send a command
// to slot 0 and compare floats with the tolerance of plan.md. The map text helpers are those of
// T06.

#include <doctest/doctest.h>

#include "map/map.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include "acceptance/T06-player-movement/fixture_maps.h"

#include <glm/glm.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace scene {

// --- Floats --------------------------------------------------------------------------------------

inline constexpr float kTolerance = 0.001f; // plan.md: the tolerance for a float

inline bool isNear(float value, float target, float tolerance = kTolerance) {
    return std::abs(value - target) <= tolerance;
}

inline bool isNear(glm::vec3 value, glm::vec3 target, float tolerance = kTolerance) {
    return isNear(value.x, target.x, tolerance) && isNear(value.y, target.y, tolerance) &&
           isNear(value.z, target.z, tolerance);
}

inline std::string text(float value) { return movement::num(value); }
inline std::string text(glm::vec3 value) { return "(" + movement::vec(value) + ")"; }

// Fails when a float or a vec3 is further than kTolerance from `target`, and prints both.
#define CHECK_NEAR(value, target)                                                                  \
    CHECK_MESSAGE(scene::isNear(value, target), scene::text(value)                                 \
                                                    << " is not " << scene::text(target))

inline float horizontal(glm::vec3 v) { return glm::length(glm::vec2(v.x, v.y)); }

// The view vectors of PLAN 5, written out here so that a test of `render` has its own values.
inline glm::vec3 forwardOf(float yaw, float pitch) {
    const float y = glm::radians(yaw);
    const float p = glm::radians(pitch);
    return {std::cos(p) * std::cos(y), std::cos(p) * std::sin(y), std::sin(p)};
}

inline glm::vec3 rightOf(float yaw) {
    const float y = glm::radians(yaw);
    return {std::sin(y), -std::cos(y), 0.0f};
}

// --- The world -----------------------------------------------------------------------------------

// `map` must outlive `world`.
inline void loadWorld(p341::World &world, const p341::MapData &map, const p341::MatchConfig &config,
                      std::uint64_t seed = 1) {
    const p341::LoadResult result = world.load(map, config, seed);
    INFO(result.message);
    REQUIRE(result.ok);
}

inline p341::PlayerState &playerOf(p341::WorldState &state, int slot) {
    return state.players[static_cast<std::size_t>(slot)];
}

inline const p341::PlayerState &playerOf(const p341::WorldState &state, int slot) {
    return state.players[static_cast<std::size_t>(slot)];
}

// `base` after `edit` changed it, as the world holds it after restoreState (PLAN 11).
template <typename Edit>
p341::WorldState stateWith(p341::World &world, const p341::WorldState &base, Edit edit) {
    p341::WorldState state = base;
    edit(state);
    world.restoreState(state);
    return world.state();
}

// WorldState has no padding byte (sim/world_state.h), so its bytes are its value.
inline bool sameBytes(const p341::WorldState &a, const p341::WorldState &b) {
    return std::memcmp(&a, &b, sizeof(p341::WorldState)) == 0;
}

inline std::vector<int> activeSlots(const p341::WorldState &state) {
    std::vector<int> slots;
    for (int slot = 0; slot < p341::kMaxPlayers; ++slot) {
        if (playerOf(state, slot).active) {
            slots.push_back(slot);
        }
    }
    return slots;
}

// --- Commands ------------------------------------------------------------------------------------

// Full forward along `yaw`.
inline p341::UserCmd forwardCmd(float yaw) {
    p341::UserCmd cmd{};
    cmd.yaw = yaw;
    cmd.forward = 1.0f;
    return cmd;
}

// One tick. Slot 0 gets `cmd` and every other slot an empty command.
inline void tick(p341::World &world, const p341::UserCmd &cmd) {
    std::array<p341::UserCmd, p341::kMaxPlayers> cmds{};
    cmds[0] = cmd;
    world.tick(cmds);
}

} // namespace scene
