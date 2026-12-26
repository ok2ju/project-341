#pragma once

// Helpers for the tests of T07: load a world, place any slot through restoreState, send commands to
// several slots and compute overlap and contact from state(). The map text helpers are those of
// T06 (choice 5 of plan.md).

#include <doctest/doctest.h>

#include "map/map.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/trace.h"
#include "sim/user_cmd.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "acceptance/T06-player-movement/fixture_maps.h"

#include <glm/glm.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>

namespace players {

// The tolerances of plan.md. Two boxes touch when the gap between them is above 0 and at most
// kTouchGap.
inline constexpr float kPositionTolerance = 0.1f;
inline constexpr float kSpeedTolerance = 0.01f;
inline constexpr float kTouchGap = 0.1f;

// The slots of plan.md: `M` is the mover, `B` is an enemy or, with teamSize 2, a teammate.
inline constexpr int kMover = 0;
inline constexpr int kTeammate = 1;
inline constexpr int kEnemy = 5;

using Commands = std::array<p341::UserCmd, p341::kMaxPlayers>;

inline bool isNear(float value, float target, float tolerance) {
    return std::abs(value - target) <= tolerance;
}

// --- The world -----------------------------------------------------------------------------------

// `map` must outlive `world`.
inline void loadWorld(p341::World &world, const p341::MapData &map, const p341::MatchConfig &config,
                      std::uint64_t seed = 1) {
    const p341::LoadResult result = world.load(map, config, seed);
    INFO(result.message);
    REQUIRE(result.ok);
}

inline const p341::PlayerState &playerOf(const p341::World &world, int slot) {
    return world.state().players[static_cast<std::size_t>(slot)];
}

inline std::string text(const p341::PlayerState &state) {
    return "origin " + movement::vec(state.origin) + ", velocity " + movement::vec(state.velocity) +
           (state.grounded ? ", grounded" : ", airborne") + (state.crouched ? ", crouched" : "") +
           (state.alive ? "" : ", dead");
}

// Puts the player of `slot` at `origin`, at rest.
inline void place(p341::World &world, int slot, glm::vec3 origin, bool grounded,
                  bool crouched = false) {
    p341::WorldState state = world.state();
    p341::PlayerState &player = state.players[static_cast<std::size_t>(slot)];
    player.origin = origin;
    player.velocity = glm::vec3(0.0f);
    player.grounded = grounded;
    player.crouched = crouched;
    world.restoreState(state);
}

// `origin` is 24 above a floor, or the head of a player (`headOf`).
inline void placeOnGround(p341::World &world, int slot, glm::vec3 origin, bool crouched = false) {
    place(world, slot, origin, true, crouched);
}

inline void placeInAir(p341::World &world, int slot, glm::vec3 origin) {
    place(world, slot, origin, false);
}

inline void kill(p341::World &world, int slot) {
    p341::WorldState state = world.state();
    state.players[static_cast<std::size_t>(slot)].alive = false;
    world.restoreState(state);
}

// --- Boxes ---------------------------------------------------------------------------------------

inline glm::vec3 boxMins(const p341::PlayerState &player) {
    return player.origin + p341::kPlayerMins;
}

inline glm::vec3 boxMaxs(const p341::PlayerState &player) {
    return player.origin + p341::playerMaxs(player.crouched);
}

// Two boxes overlap when they share volume. Boxes that only touch do not.
inline bool overlap(const p341::PlayerState &a, const p341::PlayerState &b) {
    return glm::all(glm::lessThan(boxMins(a), boxMaxs(b))) &&
           glm::all(glm::lessThan(boxMins(b), boxMaxs(a)));
}

// The pairs of living players that overlap, or with `margin` that are closer than `margin` on
// every axis.
inline int overlapCount(const p341::World &world, float margin = 0.0f) {
    const auto &all = world.state().players;
    int count = 0;
    for (std::size_t i = 0; i < all.size(); ++i) {
        for (std::size_t j = i + 1; j < all.size(); ++j) {
            const bool bothBlock = all[i].active && all[i].alive && all[j].active && all[j].alive;
            if (bothBlock && glm::all(glm::lessThan(boxMins(all[i]), boxMaxs(all[j]) + margin)) &&
                glm::all(glm::lessThan(boxMins(all[j]), boxMaxs(all[i]) + margin))) {
                ++count;
            }
        }
    }
    return count;
}

// The gap between the east face of `west` and the west face of `east`.
inline float gapX(const p341::PlayerState &west, const p341::PlayerState &east) {
    return boxMins(east).x - boxMaxs(west).x;
}

// True when the east face of `west` touches the west face of `east`.
inline bool touchesAlongX(const p341::PlayerState &west, const p341::PlayerState &east) {
    const float gap = gapX(west, east);
    const bool facesMeet = boxMins(west).y < boxMaxs(east).y && boxMins(east).y < boxMaxs(west).y &&
                           boxMins(west).z < boxMaxs(east).z && boxMins(east).z < boxMaxs(west).z;
    return gap > 0.0f && gap <= kTouchGap && facesMeet;
}

// The origin Z of a player whose box stands on the top of the box of `below`.
inline float headZ(const p341::PlayerState &below) {
    return below.origin.z + p341::playerMaxs(below.crouched).z - p341::kPlayerMins.z;
}

// Where a player rests on the head of `below`: a trace stops kTraceStopDistance above the box.
inline glm::vec3 headOf(const p341::PlayerState &below) {
    return {below.origin.x, below.origin.y, headZ(below) + p341::kTraceStopDistance};
}

// The rest rule of plan.md: grounded, with the origin Z at `headZ` plus 0 to 0.1.
inline bool isOnHead(const p341::PlayerState &upper, const p341::PlayerState &below) {
    return upper.grounded && upper.origin.z >= headZ(below) &&
           upper.origin.z <= headZ(below) + kPositionTolerance;
}

// A player at rest on a floor of height `floorZ` has its origin 24 above it (PLAN 5).
inline bool isOnFloor(const p341::PlayerState &state, float floorZ) {
    const float rest = floorZ - p341::kPlayerMins.z;
    return state.grounded && state.origin.z >= rest && state.origin.z <= rest + kPositionTolerance;
}

// "Does not move": the origin and the velocity keep their values.
inline bool hasSameMotion(const p341::PlayerState &a, const p341::PlayerState &b) {
    return a.origin == b.origin && a.velocity == b.velocity;
}

// --- Commands ------------------------------------------------------------------------------------

// Full forward along `yaw`.
inline p341::UserCmd forwardCmd(float yaw = 0.0f, std::uint16_t buttons = 0) {
    p341::UserCmd cmd{};
    cmd.yaw = yaw;
    cmd.forward = 1.0f;
    cmd.buttons = buttons;
    return cmd;
}

// Buttons only.
inline p341::UserCmd buttonCmd(std::uint16_t buttons) {
    p341::UserCmd cmd{};
    cmd.buttons = buttons;
    return cmd;
}

// One tick. The player of `slot` gets `cmd` and every other slot an empty command.
inline void advance(p341::World &world, int slot, const p341::UserCmd &cmd) {
    Commands cmds{};
    cmds[static_cast<std::size_t>(slot)] = cmd;
    world.tick(cmds);
}

// One tick with empty commands.
inline void advance(p341::World &world) { world.tick(Commands{}); }

// --- Results -------------------------------------------------------------------------------------

// The events of `type` that the last tick emitted for `slot`.
inline int eventCount(const p341::World &world, p341::EventType type, int slot) {
    int count = 0;
    for (const p341::GameEvent &event : world.events()) {
        if (event.type == type && event.player == slot) {
            ++count;
        }
    }
    return count;
}

// The ticks on which a rule did not hold. A test checks `count == 0` once after its loop and
// captures `firstTick` for the message.
struct BrokenTicks {
    int count = 0;
    int firstTick = 0;

    void add(int tick, bool isBroken) {
        if (isBroken) {
            firstTick = count == 0 ? tick : firstTick;
            ++count;
        }
    }
};

} // namespace players
