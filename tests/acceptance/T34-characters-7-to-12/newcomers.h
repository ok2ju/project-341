#pragma once

// Helpers for the tests of T34: the eighteen skills and the six weapons of the characters 7 to 12,
// by code name, a strip that a test restores, a ramp, and a comparison of two worlds that knows the
// new fields. The rest comes from the locked folder of T32 and the folders that it includes.
//
// "Rules for the tests" of plan.md: a character is found by its code name, a skill by its
// `CharacterRow` and a weapon by its `signatureWeapon`, and each number of the design is read from
// its row or its constant.

// First, so that a missing name of T34 is the first error of a program without the code.
#include "sim/skill.h"

namespace newcomers {
using p341::kTeleportRise;
} // namespace newcomers

#include <doctest/doctest.h>

#include "map/map.h"
#include "sim/limits.h"
#include "sim/trace.h"
#include "sim/user_cmd.h"
#include "sim/view.h"
#include "sim/weapon.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include "acceptance/T32-characters-3-to-6/roster.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace newcomers {

using roster::Gun;
using roster::GunWorld;
using roster::isNearVector;
using roster::kUpward;
using roster::sendAway;
using roster::sendAwayAllBut;
using skills::kEnemy;          // 5
using skills::kSecondEnemy;    // 6
using skills::kSecondTeammate; // 2
using skills::kTeammate;       // 1
using skills::kThirdEnemy;     // 7
using skills::kUser;           // 0
using skills::Skill;
using skills::SkillWorld;

// --- The tables ----------------------------------------------------------------------------------

// The characters 6 to 11, in the order of their IDs.
inline constexpr std::array<std::string_view, 6> kNames{"Pike", "Dune",  "Rook",
                                                        "Vale", "Ember", "Quill"};

inline Skill moveOf(std::string name, std::string_view character) {
    return roster::skillOf(std::move(name), character, p341::SkillCategory::Movement);
}
inline Skill controlOf(std::string name, std::string_view character) {
    return roster::skillOf(std::move(name), character, p341::SkillCategory::Control);
}
inline Skill protectOf(std::string name, std::string_view character) {
    return roster::skillOf(std::move(name), character, p341::SkillCategory::Protect);
}

inline Skill blink() { return moveOf("Blink", "Pike"); }
inline Skill tar() { return controlOf("Tar", "Pike"); }
inline Skill patch() { return protectOf("Patch", "Pike"); }
inline Skill slip() { return moveOf("Slip", "Dune"); }
inline Skill shroud() { return controlOf("Shroud", "Dune"); }
inline Skill plate() { return protectOf("Plate", "Dune"); }
inline Skill drift() { return moveOf("Drift", "Rook"); }
inline Skill reel() { return controlOf("Reel", "Rook"); }
inline Skill bulwark() { return protectOf("Bulwark", "Rook"); }
inline Skill cord() { return moveOf("Cord", "Vale"); }
inline Skill surge() { return controlOf("Surge", "Vale"); }
inline Skill spring() { return protectOf("Spring", "Vale"); }
inline Skill flicker() { return moveOf("Flicker", "Ember"); }
inline Skill kicker() { return controlOf("Kicker", "Ember"); }
inline Skill screen() { return protectOf("Screen", "Ember"); }
inline Skill relay() { return moveOf("Relay", "Quill"); }
inline Skill mire() { return controlOf("Mire", "Quill"); }
inline Skill ward() { return protectOf("Ward", "Quill"); }

inline Gun gunOf(std::string name, std::string_view character) {
    return {std::move(name), loadout::idOf(character)};
}

inline Gun coilGun() { return gunOf("coil gun", "Pike"); }
inline Gun stinger() { return gunOf("stinger", "Dune"); }
inline Gun handCannon() { return gunOf("hand cannon", "Rook"); }
inline Gun dartGun() { return gunOf("dart gun", "Vale"); }
inline Gun chokeGun() { return gunOf("choke gun", "Ember"); }
inline Gun thumper() { return gunOf("thumper", "Quill"); }

inline std::vector<Gun> allGuns() {
    return {coilGun(), stinger(), handCannon(), dartGun(), chokeGun(), thumper()};
}

// --- Places --------------------------------------------------------------------------------------

// `skills::arena` with a ramp of 1 in 2 from X 0 to X 256. The player walks on it.
inline p341::MapData rampArena() { return skills::arena(movement::wedge(0.0f, 256.0f, 128.0f)); }

inline float rampZ(float x) { return x * 0.5f; }

// --- State ---------------------------------------------------------------------------------------

// A strip of `skill` that slot `owner` put there: from `origin` to `origin` + `way`.
inline p341::Area stripOf(const Skill &skill, glm::vec3 origin, glm::vec3 way, int owner,
                          std::int32_t ticks) {
    p341::Area area = roster::areaOf(skill, origin, owner, ticks);
    area.way = way;
    return area;
}

inline std::int32_t chargeOf(const p341::World &world, int slot = kUser) {
    return players::playerOf(world, slot).chargeTimer;
}

inline void setCharge(p341::World &world, std::int32_t charge, int slot = kUser) {
    shots::editPlayer(world, slot,
                      [charge](p341::PlayerState &player) { player.chargeTimer = charge; });
}

// `roster::isTouched` with the effect that T34 adds.
inline bool isTouched(const p341::World &a, const p341::World &b, int slot) {
    return roster::isTouched(a, b, slot) ||
           !(skills::running(players::playerOf(a, slot).airEffect) ==
             skills::running(players::playerOf(b, slot).airEffect));
}

// Nobody stands in a brush, in another player or outside the map.
inline bool isClear(const p341::World &world) {
    return p341::isValid(world) && players::overlapCount(world) == 0;
}

// The speed that `slot` gets from rest in one tick of full forward. It shows each slow.
inline float firstGain(p341::World world, int slot) {
    shots::editPlayer(world, slot,
                      [](p341::PlayerState &player) { player.velocity = glm::vec3(0.0f); });
    players::advance(world, slot, players::forwardCmd());
    return skills::flatSpeed(world, slot);
}

inline p341::GameEvent useEvent(const p341::World &world) {
    return shots::theEvent(world, p341::EventType::SkillUse);
}

// The damage of one shot of the base weapon of `attacker` at the body of `victim`, in a copy.
inline float damageNow(p341::World world, int attacker, int victim) {
    shots::shootAt(world, attacker, shots::targetPoint(world, victim, p341::HitZone::Body));
    const p341::GameEvent damage = shots::theEvent(world, p341::EventType::Damage);
    REQUIRE(int{damage.player} == victim);
    return damage.amount;
}

} // namespace newcomers
