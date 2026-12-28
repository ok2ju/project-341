#pragma once

// Helpers for the tests of T19: the fixture maps with spawn points, a started world, one
// PathFollower driven through UserCmd, and the rules of plan.md that hold on every call. The map
// text, the player helpers and the graph helpers are those of T06, T07 and T18.

#include <doctest/doctest.h>

#include "bots/nav_graph.h"
#include "bots/path_follower.h"
#include "map/map.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/view.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include "acceptance/T06-player-movement/fixture_maps.h"
#include "acceptance/T07-player-collision/players.h"
#include "acceptance/T18-navigation/nav.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <queue>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace follow {

using players::playerOf;

inline constexpr float kDirectionTolerance = 0.001f;            // plan.md: equal wish directions
inline constexpr int kArenaLimitTicks = 30 * p341::kTickRate;   // PLAN 12, T19: 30 s on arena01
inline constexpr int kFixtureLimitTicks = 10 * p341::kTickRate; // plan.md: 10 s on a fixture
inline constexpr int kIdleCalls = 2 * p341::kStuckWindowTicks;  // plan.md: the calls of a refusal
inline constexpr float kYawStep = 37.0f; // degrees. The yaw of a run turns by this on every call

// --- Fixture maps --------------------------------------------------------------------------------

// The step room of T18 with spawn points: X and Y from -96 to 96, floor at Z 0, and a block of
// `height` from X 16 to the east wall. The node (0, 0) stands on the floor and the node (32, 0) on
// the block. Both spawn points are on the floor, off the row Y 0.
inline p341::MapData stepMap(float height) {
    return nav::roomMap({-112.0f, -112.0f, 0.0f}, {112.0f, 112.0f, 512.0f},
                        movement::box({16.0f, -112.0f, 0.0f}, {112.0f, 112.0f, height}, "trim"),
                        movement::spawn({-96.0f, -96.0f, 24.0f}, 0.0f, 0) +
                            movement::spawn({-96.0f, 96.0f, 24.0f}, 0.0f, 1));
}

// The corridor of T18 with spawn points: one row of 10 nodes, X 0 to 288, Y 0. Side 0 starts on
// the node (0, 0). Side 1 starts on the node (160, 0), so the player of slot 5 blocks the corridor.
inline p341::MapData corridorMap(std::string_view brushes = "", float maxY = 16.0f) {
    return nav::roomMap({-16.0f, -16.0f, 0.0f}, {304.0f, maxY, 128.0f}, brushes,
                        movement::spawn({0.0f, 0.0f, 24.0f}, 0.0f, 0) +
                            movement::spawn({160.0f, 0.0f, 24.0f}, 180.0f, 1));
}

// Two corridors from the node (0, 0) to the node (288, 0), each one node wide. The short one is
// the row Y 0: 9 links. The long one goes north along X 0, east along the row Y 128 and south along
// X 288: 17 links. Side 1 starts on the node (160, 0) of the short corridor.
inline p341::MapData ringMap() {
    return corridorMap(movement::box({16.0f, 16.0f, 0.0f}, {272.0f, 112.0f, 128.0f}, "wall"),
                       144.0f);
}

// A flat room for two players on each team: nodes from X -224 to 224 and from Y -160 to 160. The
// four spawn points are its corners, so a player that a test does not place stands out of the way.
inline p341::MapData yardMap() {
    return nav::roomMap({-240.0f, -176.0f, 0.0f}, {240.0f, 176.0f, 128.0f}, "",
                        movement::spawn({-224.0f, -160.0f, 24.0f}, 0.0f, 0) +
                            movement::spawn({-224.0f, 160.0f, 24.0f}, 0.0f, 0) +
                            movement::spawn({224.0f, -160.0f, 24.0f}, 180.0f, 1) +
                            movement::spawn({224.0f, 160.0f, 24.0f}, 180.0f, 1));
}

// --- The world -----------------------------------------------------------------------------------

// Loads the world and runs the one tick that starts the first round. A follower gives no command
// in Freeze, and a world is in Freeze after its load.
inline void startWorld(p341::World &world, const p341::MapData &map,
                       const p341::MatchConfig &config, std::uint64_t seed = 1) {
    players::loadWorld(world, map, config, seed);
    players::advance(world);
    REQUIRE(world.state().phase == p341::MatchPhase::Playing);
}

// Puts the player of `slot` on the ground at `origin` with `velocity`.
inline void put(p341::World &world, int slot, glm::vec3 origin, glm::vec3 velocity) {
    p341::WorldState state = world.state();
    p341::PlayerState &player = state.players[static_cast<std::size_t>(slot)];
    player.origin = origin;
    player.velocity = velocity;
    player.grounded = true;
    player.crouched = false;
    world.restoreState(state);
}

// --- Commands ------------------------------------------------------------------------------------

inline glm::vec2 flat(glm::vec3 v) { return {v.x, v.y}; }

// The vector with the length 1, or zero for a zero vector.
inline glm::vec2 unit(glm::vec2 v) {
    const float length = glm::length(v);
    return length > 0.0f ? v / length : glm::vec2(0.0f);
}

inline std::string text(glm::vec2 v) {
    return "(" + movement::num(v.x) + " " + movement::num(v.y) + ")";
}

inline bool moves(const p341::UserCmd &cmd) { return cmd.forward != 0.0f || cmd.right != 0.0f; }

// "No command" of plan.md.
inline bool isNoCommand(const p341::UserCmd &cmd) { return !moves(cmd) && cmd.buttons == 0; }

// The wish of a command in the world (plan.md, Terms), as a horizontal direction of length 1.
inline glm::vec2 wishDirection(const p341::UserCmd &cmd) {
    return unit(flat(p341::viewForward(cmd.yaw, 0.0f) * cmd.forward +
                     p341::viewRight(cmd.yaw) * cmd.right));
}

inline bool isSameDirection(glm::vec2 a, glm::vec2 b) {
    return std::abs(a.x - b.x) <= kDirectionTolerance && std::abs(a.y - b.y) <= kDirectionTolerance;
}

// The yaw of the call `call` of a run. It differs on every call, so a follower that ignores the
// yaw walks in circles.
inline float yawOf(int call) {
    return std::fmod(static_cast<float>(call) * kYawStep, 360.0f) - 180.0f;
}

// The command rules of plan.md for one command, or an empty text. The yaw is checked on a command
// that moves or jumps: the rules give no yaw to "no command".
inline std::string commandFault(const p341::UserCmd &cmd, float yaw) {
    if (!std::isfinite(cmd.forward) || !std::isfinite(cmd.right)) {
        return "forward or right is not a finite number";
    }
    if (cmd.pitch != 0.0f) {
        return "pitch is " + movement::num(cmd.pitch);
    }
    if (cmd.weapon != 0) {
        return "weapon is " + std::to_string(cmd.weapon);
    }
    if ((cmd.buttons & ~p341::kButtonJump) != 0) {
        return "buttons are " + std::to_string(cmd.buttons);
    }
    if (!isNoCommand(cmd) && cmd.yaw != yaw) {
        return "yaw is " + movement::num(cmd.yaw) + " for the argument " + movement::num(yaw);
    }
    const float size = std::max(std::abs(cmd.forward), std::abs(cmd.right));
    if (moves(cmd) && !nav::isNear(size, 1.0f, kDirectionTolerance)) {
        return "the larger of forward and right is " + movement::num(size);
    }
    return "";
}

// --- The path ------------------------------------------------------------------------------------

// "Reached" of plan.md.
inline bool hasReached(const p341::PlayerState &player, glm::vec3 nodeOrigin) {
    return glm::distance(flat(player.origin), flat(nodeOrigin)) <= p341::kPathArriveDistance &&
           std::abs(player.origin.z - nodeOrigin.z) <= p341::MoveTuning{}.stepHeight;
}

inline std::vector<glm::vec3> pathOf(const p341::PathFollower &follower) {
    const std::span<const glm::vec3> path = follower.path();
    return {path.begin(), path.end()};
}

inline std::vector<glm::vec3> originsOf(const p341::NavGraph &graph, const p341::NavPath &path) {
    std::vector<glm::vec3> origins;
    for (const int node : path.nodes) {
        origins.push_back(nav::originOf(graph, node));
    }
    return origins;
}

inline bool holds(const std::vector<glm::vec3> &path, glm::vec3 origin) {
    return std::find(path.begin(), path.end(), origin) != path.end();
}

// True when `tail` is the end of `whole`, or all of it.
inline bool isSuffix(const std::vector<glm::vec3> &tail, const std::vector<glm::vec3> &whole) {
    return tail.size() <= whole.size() &&
           std::equal(tail.begin(), tail.end(),
                      whole.end() - static_cast<std::ptrdiff_t>(tail.size()));
}

inline int countLinks(const p341::NavGraph &graph, const p341::NavPath &path,
                      p341::NavLinkKind kind) {
    int count = 0;
    for (std::size_t step = 1; step < path.nodes.size(); ++step) {
        const p341::NavLink *link = nav::linkBetween(graph, path.nodes[step - 1], path.nodes[step]);
        count += link != nullptr && link->kind == kind ? 1 : 0;
    }
    return count;
}

// The smallest cost in seconds from `from` to `to`, by a search of the test over navLinks that
// follows no link of the kind `without` and enters no node `avoid`. kNavUnreachable: no such path.
inline float searchSeconds(const p341::NavGraph &graph, int from, int to, int avoid,
                           const p341::NavLinkKind *without = nullptr) {
    REQUIRE(nav::isNode(graph, from));
    REQUIRE(nav::isNode(graph, to));
    std::vector<float> times(graph.nodes.size(), p341::kNavUnreachable);
    using Entry = std::pair<float, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
    times[static_cast<std::size_t>(from)] = 0.0f;
    open.emplace(0.0f, from);
    while (!open.empty()) {
        const auto [seconds, node] = open.top();
        open.pop();
        if (seconds > times[static_cast<std::size_t>(node)]) {
            continue;
        }
        for (const p341::NavLink &link : p341::navLinks(graph, node)) {
            if (link.to == avoid || (without != nullptr && link.kind == *without)) {
                continue;
            }
            const float next = seconds + link.seconds;
            if (next < times[static_cast<std::size_t>(link.to)]) {
                times[static_cast<std::size_t>(link.to)] = next;
                open.emplace(next, link.to);
            }
        }
    }
    return times[static_cast<std::size_t>(to)];
}

// True when a path from `from` to `to` exists that uses no link of the kind `kind`.
inline bool isReachableWithout(const p341::NavGraph &graph, int from, int to,
                               p341::NavLinkKind kind) {
    return searchSeconds(graph, from, to, -1, &kind) != p341::kNavUnreachable;
}

// True when the link of `route` that ends on `waypoint` is a jump link.
inline bool endsJumpLink(const p341::NavGraph &graph, const p341::NavPath &route,
                         glm::vec3 waypoint) {
    for (std::size_t step = 1; step < route.nodes.size(); ++step) {
        if (nav::originOf(graph, route.nodes[step]) == waypoint) {
            return nav::kindBetween(graph, route.nodes[step - 1], route.nodes[step]) == "jump";
        }
    }
    return false;
}

// --- A run ---------------------------------------------------------------------------------------

// One call of `step` and one tick. The player of `slot` gets the command, when it has a slot.
inline p341::UserCmd stepAndTick(p341::World &world, p341::PathFollower &follower,
                                 const p341::NavGraph &graph, int slot, glm::vec3 destination,
                                 float yaw) {
    const p341::UserCmd cmd = follower.step(world, graph, destination, yaw);
    players::Commands cmds{};
    if (slot >= 0 && slot < p341::kMaxPlayers) {
        cmds[static_cast<std::size_t>(slot)] = cmd;
    }
    world.tick(cmds);
    return cmd;
}

// What one trip to a goal node gave.
struct Trip {
    bool reached = false;      // the player has reached the goal node
    int ticks = 0;             // until then, or the limit
    bool restsAtGoal = false;  // the call after the arrival gave no command
    bool hasEmptyPath = false; // and an empty path
    int jumpEvents = 0;        // Jump events of the slot
    int padEvents = 0;         // JumpPad events of the slot
    int flightCalls = 0;       // calls from onJumpPad until grounded
    nav::Faults faults;        // the command, jump and jump pad rules of plan.md, on every call
};

// Drives the follower of `slot` to the node `goal`: `step`, the command into the slot, `tick`, for
// at most `limit` ticks. Every other slot gets an empty command. The yaw differs on every call.
// With `route`, the path that the follower must hold, a jump needs a jump link to the first
// waypoint. That check ends with the first stuck event, which gives the follower another path.
inline Trip travel(p341::World &world, p341::PathFollower &follower, const p341::NavGraph &graph,
                   int slot, int goal, int limit, const p341::NavPath *route = nullptr) {
    const glm::vec3 target = nav::originOf(graph, goal);
    Trip trip;
    bool isInFlight = false;
    bool hadJump = false;
    for (; trip.ticks < limit && !hasReached(playerOf(world, slot), target); ++trip.ticks) {
        const p341::PlayerState before = playerOf(world, slot);
        const float yaw = yawOf(trip.ticks);
        const p341::UserCmd cmd = follower.step(world, graph, target, yaw);
        const auto fault = [&trip](const std::string &what) {
            trip.faults.add("call " + std::to_string(trip.ticks) + ": " + what);
        };
        if (const std::string broken = commandFault(cmd, yaw); !broken.empty()) {
            fault(broken);
        }
        // The jump pad rule: no command from onJumpPad until grounded.
        if (before.onJumpPad) {
            isInFlight = true;
        } else if (before.grounded) {
            isInFlight = false;
        }
        if (isInFlight) {
            ++trip.flightCalls;
            if (!isNoCommand(cmd)) {
                fault("a command in the jump pad flight");
            }
        }
        // The jump rule: on the ground, never on two calls in a row, and only for a jump link.
        const bool hasJump = (cmd.buttons & p341::kButtonJump) != 0;
        if (hasJump && !before.grounded) {
            fault("jump in the air");
        }
        if (hasJump && hadJump) {
            fault("jump on two calls in a row");
        }
        if (hasJump && route != nullptr && follower.stuckEvents() == 0) {
            const std::span<const glm::vec3> path = follower.path();
            if (path.empty() || !endsJumpLink(graph, *route, path.front())) {
                fault("jump with no jump link to the first waypoint");
            }
        }
        hadJump = hasJump;

        players::advance(world, slot, cmd);
        trip.jumpEvents += players::eventCount(world, p341::EventType::Jump, slot);
        trip.padEvents += players::eventCount(world, p341::EventType::JumpPad, slot);
    }
    trip.reached = hasReached(playerOf(world, slot), target);
    if (trip.reached) {
        const p341::UserCmd rest = follower.step(world, graph, target, 0.0f);
        trip.restsAtGoal = isNoCommand(rest);
        trip.hasEmptyPath = follower.path().empty();
    }
    return trip;
}

// The pass rule of a trip: the player has reached the goal node, the next call gives no command
// and an empty path, and no call broke a rule.
inline void checkArrival(const Trip &trip) {
    CHECK_MESSAGE(trip.faults.count == 0, trip.faults.report());
    CHECK_MESSAGE(trip.reached, "the goal node is not reached after " << trip.ticks << " ticks");
    if (trip.reached) {
        CHECK(trip.restsAtGoal);
        CHECK(trip.hasEmptyPath);
    }
}

} // namespace follow
