#pragma once

// Helpers for the tests of T32: the twelve skills and the four weapons of the characters 3 to 6, by
// code name, an area and a projectile that a test restores, and a comparison of two worlds. The
// maps, the player helpers, the shot helpers, the loadout helpers and the skill helpers come from
// the locked folders of T06, T07, T10, T12, T13, T26, T27 and T28.
//
// "Rules for the tests" of plan.md: a character is found by its code name, a skill by its
// `CharacterRow` and a weapon by its `signatureWeapon`, and each number of the design is read from
// its row or its constant.

// First, so that a missing name of T32 is the first error of a program without the code.
#include "sim/skill.h"

namespace roster {
using p341::isCloudBetween;
using p341::kTetherArriveDistance;
} // namespace roster

#include <doctest/doctest.h>

#include "map/map.h"
#include "sim/character.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/trace.h"
#include "sim/user_cmd.h"
#include "sim/view.h"
#include "sim/weapon.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include "acceptance/T06-player-movement/fixture_maps.h"
#include "acceptance/T07-player-collision/players.h"
#include "acceptance/T10-teams-spawns-and-rounds/rounds.h"
#include "acceptance/T12-base-weapon-and-damage/shots.h"
#include "acceptance/T26-characters-and-loadout/loadout.h"
#include "acceptance/T27-pellets-and-zoom/signature.h"
#include "acceptance/T28-skill-system/skills.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace roster {

using signature::kToughHealth;
using skills::kEnemy;          // 5
using skills::kSecondEnemy;    // 6
using skills::kSecondTeammate; // 2
using skills::kTeammate;       // 1
using skills::kThirdEnemy;     // 7
using skills::kUser;           // 0
using skills::Skill;

inline constexpr glm::vec3 kUpward{0.0f, 0.0f, 1.0f};

// --- The tables ----------------------------------------------------------------------------------

// The six characters that exist after T32, in the order of their IDs.
inline constexpr std::array<std::string_view, 6> kNames{"Bolt", "Mast",  "Kite",
                                                        "Wren", "Flint", "Moss"};

inline Skill skillOf(std::string name, std::string_view character, p341::SkillCategory category) {
    return {std::move(name), loadout::idOf(character), category};
}

inline Skill tether() { return skillOf("Tether", "Kite", p341::SkillCategory::Movement); }
inline Skill smoke() { return skillOf("Smoke", "Kite", p341::SkillCategory::Control); }
inline Skill brace() { return skillOf("Brace", "Kite", p341::SkillCategory::Protect); }
inline Skill lift() { return skillOf("Lift", "Wren", p341::SkillCategory::Movement); }
inline Skill blast() { return skillOf("Blast", "Wren", p341::SkillCategory::Control); }
inline Skill cover() { return skillOf("Cover", "Wren", p341::SkillCategory::Protect); }
inline Skill sprint() { return skillOf("Sprint", "Flint", p341::SkillCategory::Movement); }
inline Skill drag() { return skillOf("Drag", "Flint", p341::SkillCategory::Control); }
inline Skill rally() { return skillOf("Rally", "Flint", p341::SkillCategory::Protect); }
inline Skill hop() { return skillOf("Hop", "Moss", p341::SkillCategory::Movement); }
inline Skill snare() { return skillOf("Snare", "Moss", p341::SkillCategory::Control); }
inline Skill canopy() { return skillOf("Canopy", "Moss", p341::SkillCategory::Protect); }

// A signature weapon.
struct Gun {
    std::string name;
    std::uint8_t character;

    std::uint8_t id() const { return loadout::weaponOf(character, p341::kSignatureSlot); }
    p341::WeaponRow row() const { return loadout::rowOf(id()); }
};

inline Gun rail() { return {"rail", loadout::idOf("Kite")}; }
inline Gun launcher() { return {"launcher", loadout::idOf("Wren")}; }
inline Gun lobber() { return {"lobber", loadout::idOf("Flint")}; }
inline Gun lance() { return {"lance", loadout::idOf("Moss")}; }

inline std::vector<Gun> splashGuns() { return {launcher(), lobber()}; }

// --- Worlds --------------------------------------------------------------------------------------

// `skills::SkillWorld` with the signature weapon of `gun` ready in the hand of slot 0, and enemies
// that no test shot kills. The players stand as `skills::stage` puts them.
struct GunWorld : skills::SkillWorld {
    explicit GunWorld(const Gun &gun, p341::MapData newMap = skills::arena(),
                      std::uint8_t teamB = p341::kNone)
        : SkillWorld(skills::skillConfig(gun.character, teamB), std::move(newMap)) {
        loadout::takeInHand(world, p341::kSignatureSlot, kUser);
        for (const int enemy : {kEnemy, kSecondEnemy, kThirdEnemy}) {
            signature::setHealth(world, enemy, kToughHealth);
        }
    }
};

// Far away from every place that a test uses, in the corners of the room.
inline void sendAway(p341::World &world, int slot) {
    const float side = p341::teamOf(slot) == rounds::kTeamA ? -900.0f : 900.0f;
    players::placeOnGround(world, slot,
                           {side, 700.0f + 60.0f * static_cast<float>(slot % 5), 24.0f});
}

inline void sendAwayAllBut(p341::World &world, const std::vector<int> &staying) {
    for (const int slot : skills::kActiveSlots) {
        bool isStaying = false;
        for (const int other : staying) {
            isStaying = isStaying || other == slot;
        }
        if (!isStaying) {
            sendAway(world, slot);
        }
    }
}

inline p341::Area areaOf(const Skill &skill, glm::vec3 origin, int owner, std::int32_t ticks) {
    p341::Area area = skills::areaOf(origin, owner, ticks);
    area.skill = skill.id();
    return area;
}

inline p341::Projectile projectileOf(const Gun &gun, int owner, glm::vec3 origin,
                                     glm::vec3 velocity,
                                     std::int32_t ticks = p341::kProjectileTicks) {
    p341::Projectile projectile;
    projectile.origin = origin;
    projectile.velocity = velocity;
    projectile.ticksLeft = ticks;
    projectile.owner = static_cast<std::uint8_t>(owner);
    projectile.weapon = gun.id();
    return projectile;
}

// `projectiles` in the first places of the array and every other place free.
inline void setProjectiles(p341::World &world, const std::vector<p341::Projectile> &projectiles) {
    skills::editState(world, [&projectiles](p341::WorldState &state) {
        state.projectiles = {};
        for (std::size_t i = 0; i < projectiles.size(); ++i) {
            state.projectiles[i] = projectiles[i];
        }
    });
}

inline int activeProjectiles(const p341::World &world) {
    int count = 0;
    for (const p341::Projectile &projectile : world.state().projectiles) {
        count += projectile.ticksLeft > 0 ? 1 : 0;
    }
    return count;
}

// One tick in which a projectile of `owner` ends at `point`: it has no speed and one tick left.
inline void explodeAt(p341::World &world, const Gun &gun, int owner, glm::vec3 point) {
    setProjectiles(world, {projectileOf(gun, owner, point, glm::vec3(0.0f), 1)});
    players::advance(world);
}

// The point of the box of `player` that is nearest to `point`.
inline glm::vec3 nearestOnBox(const p341::PlayerState &player, glm::vec3 point) {
    return glm::clamp(point, players::boxMins(player), players::boxMaxs(player));
}

// --- Results -------------------------------------------------------------------------------------

// True when `slot` does not have the same velocity, health, shield and timed effects in both
// worlds. `a` and `b` start from one state and get the same commands but for the skill or the shot
// of the test.
inline bool isTouched(const p341::World &a, const p341::World &b, int slot) {
    using skills::running;
    const p341::PlayerState &one = players::playerOf(a, slot);
    const p341::PlayerState &two = players::playerOf(b, slot);
    return one.velocity != two.velocity || one.health != two.health || one.shield != two.shield ||
           !(running(one.gravityEffect) == running(two.gravityEffect)) ||
           !(running(one.shieldEffect) == running(two.shieldEffect)) ||
           !(running(one.healEffect) == running(two.healEffect)) ||
           !(running(one.tetherEffect) == running(two.tetherEffect)) ||
           !(running(one.speedEffect) == running(two.speedEffect)) ||
           !(running(one.reductionEffect) == running(two.reductionEffect)) ||
           !(running(one.slowEffect) == running(two.slowEffect));
}

// What the world `a` gave the velocity of `slot` beyond the world `b`.
inline glm::vec3 gainOf(const p341::World &a, const p341::World &b, int slot) {
    return players::playerOf(a, slot).velocity - players::playerOf(b, slot).velocity;
}

inline bool isNearVector(glm::vec3 value, glm::vec3 expected, float tolerance = 0.05f) {
    return glm::distance(value, expected) <= tolerance;
}

// The end of the ray of an `AimPoint` skill (PLAN 14): players do not stop it.
inline glm::vec3 aimedPoint(const p341::World &world, const Skill &skill, const p341::UserCmd &cmd,
                            int slot = kUser) {
    const glm::vec3 eye = shots::eyeOf(world, slot);
    return p341::traceBox(world.map(), eye,
                          skills::along(eye, cmd.yaw, cmd.pitch, skill.row().range),
                          glm::vec3(0.0f), glm::vec3(0.0f))
        .end;
}

} // namespace roster
