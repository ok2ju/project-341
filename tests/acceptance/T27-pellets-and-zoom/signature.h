#pragma once

// Helpers for the tests of T27: the two signature weapons, the zoom fields of a player, the events
// that one shot must emit, and the ticks of a zoom-in. The maps, the player helpers, the round
// helpers, the shot helpers, the weapon helpers and the loadout helpers come from the locked
// folders of T06, T07, T10, T12, T13 and T26.
//
// "Rules for the tests" of plan.md: the characters are found by code name, and each column of a
// weapon and `kZoomInTicks` are read from the code.

#include <doctest/doctest.h>

#include "map/map.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/trace.h"
#include "sim/user_cmd.h"
#include "sim/view.h"
#include "sim/weapon.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include "acceptance/T12-base-weapon-and-damage/shots.h"
#include "acceptance/T13-spread-recoil-and-reload/weapons.h"
#include "acceptance/T26-characters-and-loadout/loadout.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <ostream>
#include <string>
#include <vector>

namespace signature {

// More health than any shot of a test takes, so a target does not die before the last pellet.
inline constexpr std::int32_t kToughHealth = 100000;

// The shooter and the target are this far apart in a "near" shot. The box of the target begins 33
// units in front of the eye. A shot at the centre of the body enters it about 13 units above the
// leg split and 7 units below the head, and the scatter gun spreads by less than 2 units.
inline constexpr glm::vec3 kNearShooter{-24.0f, 0.0f, 24.0f};
inline constexpr glm::vec3 kNearTarget{24.0f, 0.0f, 24.0f};

inline p341::WeaponRow scatterGun() {
    return loadout::rowOf(loadout::bolt(), p341::kSignatureSlot);
}
inline p341::WeaponRow longRifle() { return loadout::rowOf(loadout::mast(), p341::kSignatureSlot); }

// --- State ---------------------------------------------------------------------------------------

// The two zoom fields of a player.
struct Zoom {
    std::int32_t timer = 0;
    bool active = false;

    bool operator==(const Zoom &) const = default;
};

inline constexpr Zoom kNoZoom{0, false};
inline constexpr Zoom kZoomed{0, true};

inline std::ostream &operator<<(std::ostream &out, const Zoom &zoom) {
    return out << "zoomTimer " << zoom.timer << ", zoomed " << (zoom.active ? "true" : "false");
}

inline Zoom zoomOf(const p341::World &world, int slot = shots::kShooter) {
    const p341::PlayerState &player = players::playerOf(world, slot);
    return {player.zoomTimer, player.zoomed};
}

inline void setZoom(p341::World &world, const Zoom &zoom, int slot = shots::kShooter) {
    shots::editPlayer(world, slot, [&zoom](p341::PlayerState &player) {
        player.zoomTimer = zoom.timer;
        player.zoomed = zoom.active;
    });
}

// Slot 2 is in hand with full counts, nothing blocks a shot or a zoom, and the zoom is `zoom`.
inline void readySignature(p341::World &world, const Zoom &zoom = kNoZoom,
                           int slot = shots::kShooter) {
    loadout::takeInHand(world, p341::kSignatureSlot, slot);
    setZoom(world, zoom, slot);
}

inline void setHealth(p341::World &world, int slot, std::int32_t health, std::int32_t shield = 0) {
    shots::editPlayer(world, slot, [health, shield](p341::PlayerState &player) {
        player.health = health;
        player.shield = shield;
    });
}

// The zoom after tick `n` of a player that fulfils every condition from tick `first` on and not in
// tick `first` - 1 ("Interface" of plan.md, F is `first`).
inline Zoom zoomAfter(int n, int first) {
    if (n < first) {
        return kNoZoom;
    }
    const int left = first + p341::kZoomInTicks - n;
    return left > 0 ? Zoom{left, false} : kZoomed;
}

// --- Commands ------------------------------------------------------------------------------------

// The zoom button held, with the level view toward the west wall.
inline p341::UserCmd zoomCmd(std::uint16_t moreButtons = 0) {
    p341::UserCmd cmd{};
    cmd.yaw = weapons::kWallYaw;
    cmd.buttons = static_cast<std::uint16_t>(p341::kButtonZoom | moreButtons);
    return cmd;
}

// `zoomCmd` without the button.
inline p341::UserCmd releasedCmd() {
    p341::UserCmd cmd{};
    cmd.yaw = weapons::kWallYaw;
    return cmd;
}

// --- A shot --------------------------------------------------------------------------------------

// The events of one shot of `slot` with `cmd` and `spread`, in their order: WeaponFire, then for
// each pellet its Impact, its Damage and its Death. `state` is the state before the shot, and every
// player in it rests, so nobody moves in the tick of the shot. Each pellet has two draws of its own
// (`spreadOffset`) and a trace of its own (`traceShot`), and its damage applies before the next
// pellet.
inline std::vector<p341::GameEvent> expectedShot(const p341::MapData &map, p341::WorldState state,
                                                 int slot, const p341::UserCmd &cmd, float spread) {
    const p341::PlayerState shooter = state.players[static_cast<std::size_t>(slot)];
    const std::uint8_t weapon = p341::weaponInSlot(shooter, shooter.weaponSlot);
    const p341::WeaponRow row = loadout::rowOf(weapon);
    const auto player = static_cast<std::uint8_t>(slot);
    const glm::vec3 eye = shots::eyeOf(shooter);
    const p341::ViewAngles aim =
        p341::recoiledView({.yaw = cmd.yaw, .pitch = cmd.pitch}, shooter.recoilOffset);
    const glm::vec3 forward = p341::viewForward(aim.yaw, aim.pitch);
    const glm::vec3 right = p341::viewRight(aim.yaw);
    const glm::vec3 up = glm::cross(right, forward);

    std::vector<p341::GameEvent> events;
    events.push_back(
        {.type = p341::EventType::WeaponFire, .player = player, .param = weapon, .pos = eye});
    for (std::int32_t pellet = 0; pellet < row.pelletCount; ++pellet) {
        const glm::vec2 offset = p341::spreadOffset(state.rng, spread * p341::kShotRange);
        const glm::vec3 end = eye + forward * p341::kShotRange + right * offset.x + up * offset.y;
        const p341::ShotTrace hit = p341::traceShot(map, state, slot, eye, end);
        events.push_back({.type = p341::EventType::Impact,
                          .player = player,
                          .other = hit.player,
                          .param = weapon,
                          .pos = eye,
                          .pos2 = hit.trace.end});
        if (hit.player == p341::kNone) {
            continue;
        }
        const std::int32_t damage =
            p341::traceDamage(row, glm::distance(eye, hit.trace.end), hit.zone);
        events.push_back({.type = p341::EventType::Damage,
                          .player = hit.player,
                          .other = player,
                          .zone = hit.zone,
                          .amount = static_cast<float>(damage),
                          .pos = hit.trace.end});
        p341::PlayerState &victim = state.players[hit.player];
        const std::int32_t absorbed = std::min(victim.shield, damage);
        victim.shield -= absorbed;
        victim.health -= damage - absorbed;
        if (victim.health <= 0) {
            victim.alive = false;
            events.push_back({.type = p341::EventType::Death,
                              .player = hit.player,
                              .other = player,
                              .param = weapon,
                              .zone = hit.zone});
        }
    }
    return events;
}

// The end point of the first pellet of `expectedShot`.
inline glm::vec3 expectedEnd(const p341::MapData &map, const p341::WorldState &before, int slot,
                             const p341::UserCmd &cmd, float spread) {
    return expectedShot(map, before, slot, cmd, spread)[1].pos2;
}

// The last tick emitted `expected` and nothing else.
inline void checkEvents(const p341::World &world, const std::vector<p341::GameEvent> &expected) {
    const std::string emitted = shots::eventTypes(world);
    CAPTURE(emitted);
    REQUIRE(world.events().size() == expected.size());
    for (std::size_t index = 0; index < expected.size(); ++index) {
        CAPTURE(index);
        shots::checkEvent(world.events()[index], expected[index]);
    }
}

// Fires one shot of `slot` toward `point` and checks its events against `expectedShot`. Every
// player must rest already.
inline void shootAndCheck(p341::World &world, int slot, glm::vec3 point) {
    const p341::WorldState before = world.state();
    const p341::UserCmd cmd = shots::shotCmd(world, slot, point);
    players::advance(world, slot, cmd);
    const glm::vec3 moved = players::playerOf(world, slot).origin -
                            before.players[static_cast<std::size_t>(slot)].origin;
    REQUIRE(glm::length(moved) == 0.0f);
    checkEvents(world,
                expectedShot(world.map(), before, slot, cmd, p341::currentSpread(before, slot)));
}

// The sum of `amount` of the Damage events of `victim` in the last tick.
inline std::int32_t damageTo(const p341::World &world, int victim) {
    float sum = 0.0f;
    for (const p341::GameEvent &event : shots::eventsOf(world, p341::EventType::Damage)) {
        sum += event.player == victim ? event.amount : 0.0f;
    }
    return static_cast<std::int32_t>(sum);
}

} // namespace signature
