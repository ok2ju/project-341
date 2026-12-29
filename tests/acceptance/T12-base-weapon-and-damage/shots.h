#pragma once

// Helpers for the tests of T12: the range map and the wall map, the eye and the aim of a shooter,
// one fired shot, the events of a tick, and a ray test against a box for the points that a test
// expects. The map text, the player helpers and the round helpers come from the locked folders of
// T06, T07 and T10 (choice 11 of plan.md).

#include <doctest/doctest.h>

#include "map/map.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/trace.h"
#include "sim/user_cmd.h"
#include "sim/view.h"
#include "sim/weapon.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "acceptance/T06-player-movement/fixture_maps.h"
#include "acceptance/T07-player-collision/players.h"
#include "acceptance/T10-teams-spawns-and-rounds/rounds.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

namespace shots {

// The slots of plan.md: slot 0 shoots and slot 5 is the target. With teamSize 2, slot 1
// (`players::kTeammate`) is the teammate of the shooter and slot 6 is a second enemy.
inline constexpr int kShooter = 0;
inline constexpr int kTarget = 5;
inline constexpr int kSecondEnemy = 6;

// "Within 0.1 units" of plan.md, for every point that a test expects.
inline constexpr float kPointTolerance = 0.1f;

// Where the two players of a close shot stand, in every map but the range map. The shot is about
// 241 units long: "close" of plan.md.
inline constexpr glm::vec3 kShooterSpot{-128.0f, 0.0f, 24.0f};
inline constexpr glm::vec3 kTargetSpot{128.0f, 0.0f, 24.0f};

inline const char *name(p341::HitZone zone) {
    switch (zone) {
    case p341::HitZone::None:
        return "None";
    case p341::HitZone::Head:
        return "Head";
    case p341::HitZone::Body:
        return "Body";
    case p341::HitZone::Legs:
        return "Legs";
    }
    return "?";
}

inline const char *name(p341::EventType type) {
    switch (type) {
    case p341::EventType::Jump:
        return "Jump";
    case p341::EventType::Land:
        return "Land";
    case p341::EventType::Footstep:
        return "Footstep";
    case p341::EventType::JumpPad:
        return "JumpPad";
    case p341::EventType::WeaponSwitch:
        return "WeaponSwitch";
    case p341::EventType::WeaponFire:
        return "WeaponFire";
    case p341::EventType::Impact:
        return "Impact";
    case p341::EventType::Damage:
        return "Damage";
    case p341::EventType::Death:
        return "Death";
    case p341::EventType::SkillUse:
        return "SkillUse";
    case p341::EventType::ZoneUnlock:
        return "ZoneUnlock";
    case p341::EventType::MatchPhase:
        return "MatchPhase";
    }
    return "?";
}

} // namespace shots

// doctest prints a zone by name in a failed check.
namespace p341 {

inline std::ostream &operator<<(std::ostream &out, HitZone zone) {
    return out << shots::name(zone);
}

} // namespace p341

namespace shots {

// --- The table -----------------------------------------------------------------------------------

inline p341::WeaponRow baseRow() {
    REQUIRE(p341::weaponTable().size() > static_cast<std::size_t>(p341::kBaseWeapon));
    return p341::weaponTable()[p341::kBaseWeapon];
}

// Step 1 of the damage steps for a trace, with the falloff factor given (plan.md, Interface).
inline float expectedDamage(const p341::WeaponRow &row, float factor, p341::HitZone zone) {
    float multiplier = 1.0f;
    if (zone == p341::HitZone::Head) {
        multiplier = row.headMultiplier;
    } else if (zone == p341::HitZone::Legs) {
        multiplier = row.legMultiplier;
    }
    return std::floor(static_cast<float>(row.damage) * factor * multiplier);
}

// --- Maps ----------------------------------------------------------------------------------------

// The room of flat.map with two spawn points per side: (-512, 0, 24) and (-512, 64, 24) on side 0,
// (512, 0, 24) and (512, 64, 24) on side 1. The first two face each other along Y 0.
inline p341::MapData arena() { return movement::spawnCountMap(2, 2); }

// The west face of the wall of `wallMap`.
inline constexpr float kWallX = 0.0f;

// The arena with one wall brush: X 0 to 16, Y -64 to 64, Z 0 to 128.
inline p341::MapData wallMap() {
    const std::string wall =
        movement::box({kWallX, -64.0f, 0.0f}, {kWallX + 16.0f, 64.0f, 128.0f}, "wall");
    return movement::parsed(movement::entity("worldspawn", "", movement::roomBrushes() + wall) +
                            movement::spawn({-512.0f, 0.0f, 24.0f}, 0.0f, 0) +
                            movement::spawn({-512.0f, 64.0f, 24.0f}, 0.0f, 0) +
                            movement::spawn({512.0f, 0.0f, 24.0f}, 180.0f, 1) +
                            movement::spawn({512.0f, 64.0f, 24.0f}, 180.0f, 1));
}

// The range map: a room `length` long in X around X 0, 512 wide and 256 high, with one spawn
// point per side, 64 units in front of the west wall and of the east wall.
inline p341::MapData rangeMap(float length) {
    const float half = length * 0.5f;
    const float side = 256.0f;
    const float top = 256.0f;
    const float wall = 16.0f;
    const glm::vec3 low{-half - wall, -side - wall, -wall};
    const glm::vec3 high{half + wall, side + wall, top + wall};
    const std::string brushes = movement::box(low, {high.x, high.y, 0.0f}, "floor") +
                                movement::box({low.x, low.y, top}, high, "sky") +
                                movement::box({low.x, low.y, 0.0f}, {-half, high.y, top}, "wall") +
                                movement::box({half, low.y, 0.0f}, {high.x, high.y, top}, "wall") +
                                movement::box({-half, low.y, 0.0f}, {half, -side, top}, "wall") +
                                movement::box({-half, side, 0.0f}, {half, high.y, top}, "wall");
    return movement::parsed(movement::entity("worldspawn", "", brushes) +
                            movement::spawn({-half + 64.0f, 0.0f, 24.0f}, 0.0f, 0) +
                            movement::spawn({half - 64.0f, 0.0f, 24.0f}, 180.0f, 1));
}

// --- The world -----------------------------------------------------------------------------------

// Loads the world and runs the first tick of the round, which is a Playing tick when the config
// has no freeze. A later tick then emits no MatchPhase event of a round start.
inline void startPlaying(p341::World &world, const p341::MapData &map,
                         const p341::MatchConfig &config) {
    players::loadWorld(world, map, config);
    rounds::enterPlaying(world);
}

// Changes fields of one player by name on a copy of the state and restores it.
template <typename Change> void editPlayer(p341::World &world, int slot, Change change) {
    p341::WorldState state = world.state();
    change(state.players[static_cast<std::size_t>(slot)]);
    world.restoreState(state);
}

// Slot 0 and slot 5 at rest on the floor, 256 units apart along X.
inline void placeDuel(p341::World &world) {
    players::placeOnGround(world, kShooter, kShooterSpot);
    players::placeOnGround(world, kTarget, kTargetSpot);
}

// --- Aim -----------------------------------------------------------------------------------------

inline glm::vec3 eyeOf(const p341::PlayerState &player) {
    return player.origin + glm::vec3(0.0f, 0.0f, p341::eyeHeight(player.crouched));
}

inline glm::vec3 eyeOf(const p341::World &world, int slot) {
    return eyeOf(players::playerOf(world, slot));
}

// Fire held, with the view angles `yaw` and `pitch`.
inline p341::UserCmd fireAlong(float yaw, float pitch = 0.0f, std::uint16_t moreButtons = 0) {
    p341::UserCmd cmd{};
    cmd.yaw = yaw;
    cmd.pitch = pitch;
    cmd.buttons = static_cast<std::uint16_t>(p341::kButtonFire | moreButtons);
    return cmd;
}

// Fire held, with the view from `eye` toward `point`.
inline p341::UserCmd fireAt(glm::vec3 eye, glm::vec3 point, std::uint16_t moreButtons = 0) {
    const glm::vec3 way = point - eye;
    return fireAlong(glm::degrees(std::atan2(way.y, way.x)),
                     glm::degrees(std::atan2(way.z, std::hypot(way.x, way.y))), moreButtons);
}

// The command of one shot of `slot` toward `point`. A crouched shooter keeps its crouch.
inline p341::UserCmd shotCmd(const p341::World &world, int slot, glm::vec3 point) {
    const p341::PlayerState &player = players::playerOf(world, slot);
    return fireAt(eyeOf(player), point, player.crouched ? p341::kButtonCrouch : std::uint16_t{0});
}

// "One shot" of plan.md: one tick in which `slot` holds fire with the view toward `point`. Every
// other slot gets an empty command.
inline void shootAt(p341::World &world, int slot, glm::vec3 point) {
    players::advance(world, slot, shotCmd(world, slot, point));
}

// The aim point of plan.md for `zone`, relative to the origin: the centre of the head box for
// `Head`, the centre of the part of the body box under the leg split for `Legs`, and the centre of
// the body box if not.
inline glm::vec3 aimPoint(p341::HitZone zone, bool crouched) {
    const p341::HitVolumes volumes = p341::hitVolumes(crouched);
    if (zone == p341::HitZone::Head) {
        return (volumes.headMins + volumes.headMaxs) * 0.5f;
    }
    glm::vec3 point = (volumes.bodyMins + volumes.bodyMaxs) * 0.5f;
    if (zone == p341::HitZone::Legs) {
        point.z = (volumes.bodyMins.z + volumes.legSplitZ) * 0.5f;
    }
    return point;
}

// The aim point for `zone` on the player of `slot`.
inline glm::vec3 targetPoint(const p341::World &world, int slot, p341::HitZone zone) {
    const p341::PlayerState &player = players::playerOf(world, slot);
    return player.origin + aimPoint(zone, player.crouched);
}

// The box that a hit of `zone` enters, relative to the origin: the head box for `Head`, the body
// box if not.
inline std::pair<glm::vec3, glm::vec3> zoneBox(p341::HitZone zone, bool crouched) {
    const p341::HitVolumes volumes = p341::hitVolumes(crouched);
    if (zone == p341::HitZone::Head) {
        return {volumes.headMins, volumes.headMaxs};
    }
    return {volumes.bodyMins, volumes.bodyMaxs};
}

// Where the ray from `from` along `direction` enters the box `mins` to `maxs`. Empty when the ray
// misses the box. A ray that starts inside the box enters it at `from`.
inline std::optional<glm::vec3> entryPoint(glm::vec3 from, glm::vec3 direction, glm::vec3 mins,
                                           glm::vec3 maxs) {
    float enter = 0.0f;
    float leave = std::numeric_limits<float>::max();
    for (int axis = 0; axis < 3; ++axis) {
        if (direction[axis] == 0.0f) {
            if (from[axis] < mins[axis] || from[axis] > maxs[axis]) {
                return std::nullopt;
            }
            continue;
        }
        float first = (mins[axis] - from[axis]) / direction[axis];
        float last = (maxs[axis] - from[axis]) / direction[axis];
        if (first > last) {
            std::swap(first, last);
        }
        enter = std::max(enter, first);
        leave = std::min(leave, last);
    }
    if (enter > leave) {
        return std::nullopt;
    }
    return from + direction * enter;
}

// Where a ray enters the box of `zone` of the player `target`.
inline std::optional<glm::vec3> entryPoint(glm::vec3 from, glm::vec3 direction,
                                           const p341::PlayerState &target, p341::HitZone zone) {
    const auto [mins, maxs] = zoneBox(zone, target.crouched);
    return entryPoint(from, direction, target.origin + mins, target.origin + maxs);
}

inline bool isNearPoint(glm::vec3 point, glm::vec3 expected, float tolerance = kPointTolerance) {
    return glm::distance(point, expected) <= tolerance;
}

// How far the hit of a shot of `slot` may be from `aimed`, the point that the shot meets without
// spread. The spread of PLAN 8 moves it by up to `currentSpread` times the distance from the eye.
// Read it after the shot tick: the shot uses the state after the move of the shooter.
inline float hitTolerance(const p341::World &world, int slot, glm::vec3 aimed) {
    return kPointTolerance +
           p341::currentSpread(world.state(), slot) * glm::distance(eyeOf(world, slot), aimed);
}

// --- Events --------------------------------------------------------------------------------------

// The events of `type` that the last tick emitted, in their order.
inline std::vector<p341::GameEvent> eventsOf(const p341::World &world, p341::EventType type) {
    std::vector<p341::GameEvent> found;
    for (const p341::GameEvent &event : world.events()) {
        if (event.type == type) {
            found.push_back(event);
        }
    }
    return found;
}

// The types of the events of the last tick as text: "WeaponFire Impact Damage".
inline std::string eventTypes(const p341::World &world) {
    std::string text;
    for (const p341::GameEvent &event : world.events()) {
        text += text.empty() ? "" : " ";
        text += name(event.type);
    }
    return text;
}

// The one event of `type` of the last tick.
inline p341::GameEvent theEvent(const p341::World &world, p341::EventType type) {
    const std::vector<p341::GameEvent> found = eventsOf(world, type);
    const std::string wanted = name(type);
    const std::string emitted = eventTypes(world);
    CAPTURE(wanted);
    CAPTURE(emitted);
    REQUIRE(found.size() == 1U);
    return found.front();
}

// The number of WeaponFire, Impact and Damage events of the last tick.
inline std::size_t shotEventCount(const p341::World &world) {
    return eventsOf(world, p341::EventType::WeaponFire).size() +
           eventsOf(world, p341::EventType::Impact).size() +
           eventsOf(world, p341::EventType::Damage).size();
}

// Every field of `actual` has the value of `expected`. A point may differ by `kPointTolerance`, and
// the point of a hit (`pos2` of Impact, `pos` of Damage) by `hitPointTolerance`. A field that ADR
// 6.7 does not list for the event keeps its default in `expected`.
inline void checkEvent(const p341::GameEvent &actual, const p341::GameEvent &expected,
                       float hitPointTolerance = kPointTolerance) {
    const float posTolerance =
        expected.type == p341::EventType::Damage ? hitPointTolerance : kPointTolerance;
    const float pos2Tolerance =
        expected.type == p341::EventType::Impact ? hitPointTolerance : kPointTolerance;
    const std::string event = name(expected.type);
    const std::string pos = movement::vec(actual.pos) + ", expected " + movement::vec(expected.pos);
    const std::string pos2 =
        movement::vec(actual.pos2) + ", expected " + movement::vec(expected.pos2);
    CAPTURE(event);
    CAPTURE(pos);
    CAPTURE(pos2);
    CHECK(std::string(name(actual.type)) == event);
    CHECK(int{actual.player} == int{expected.player});
    CHECK(int{actual.other} == int{expected.other});
    CHECK(int{actual.param} == int{expected.param});
    CHECK(actual.zone == expected.zone);
    CHECK(actual.amount == expected.amount);
    CHECK(isNearPoint(actual.pos, expected.pos, posTolerance));
    CHECK(isNearPoint(actual.pos2, expected.pos2, pos2Tolerance));
}

// The counts of every slot as text: "kills 1 0 .. 0 deaths 0 .. 1 .. 0".
inline std::string counts(const p341::World &world) {
    std::string kills = "kills";
    std::string deaths = "deaths";
    for (const p341::PlayerState &player : world.state().players) {
        kills += " " + std::to_string(player.kills);
        deaths += " " + std::to_string(player.deaths);
    }
    return kills + " " + deaths;
}

// `counts` of a world in which `killer` has `kills` kills and `victim` has `deaths` deaths.
inline std::string countsOf(int killer, int kills, int victim, int deaths) {
    std::string killText = "kills";
    std::string deathText = "deaths";
    for (int slot = 0; slot < p341::kMaxPlayers; ++slot) {
        killText += " " + std::to_string(slot == killer ? kills : 0);
        deathText += " " + std::to_string(slot == victim ? deaths : 0);
    }
    return killText + " " + deathText;
}

} // namespace shots
