#pragma once

// Helpers for the tests of T30: a field for three players per team, a duel of a bot with a
// character and its skills, the skill buttons of a command, and the beliefs that a test gives to
// `skillAim`. The maps, the player helpers and the duel come from the locked folders of T06, T07,
// T20, T21 and T22, and the skills by name from T28.
//
// "Rules for the tests" of plan.md: a character is found by its code name, a skill by its
// `CharacterRow`, and each threshold, range, chance and score is read from its row or constant.

// First, so that the missing header of T30 is the first error of a program without the code.
#include "bots/skill_use.h"

#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/gunner.h"
#include "bots/perception.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/skill.h"
#include "sim/user_cmd.h"
#include "sim/view.h"
#include "sim/weapon.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include "acceptance/T07-player-collision/players.h"
#include "acceptance/T21-decisions-and-round-plan/decide.h"
#include "acceptance/T22-aiming-and-gunplay/gunfight.h"
#include "acceptance/T26-characters-and-loadout/loadout.h"
#include "acceptance/T28-skill-system/skills.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <string>

namespace botskills {

using gunfight::Duel;
using gunfight::kBot;    // 0
using gunfight::kEnemy;  // 5
using gunfight::kEnemy2; // 6
using players::playerOf;
using skills::Skill;

inline constexpr int kMate = 1;
inline constexpr int kMate2 = 2;
inline constexpr int kTeamSize = 3;

// The level whose chance of a skill use is 1 (PLAN 9), so a true trigger always gives a use.
// `skillDuel` requires it from the row.
inline constexpr int kSureLevel = p341::kMaxDifficulty;

inline constexpr std::int32_t kLongTime = 1'000'000; // ticks that no test reaches
inline constexpr std::int32_t kHugeShield = 1'000'000;

// --- Places --------------------------------------------------------------------------------------

// The open field of T22 with three spawn points per side: no zone, no lane. A player on its spawn
// point is out of the view of every spot between the two screens.
inline const gunfight::Place &field() {
    static const gunfight::Place kPlace(decide::fieldMap({.spawns = kTeamSize}));
    return kPlace;
}

// A spot on the floor of the field.
inline glm::vec3 spot(float x, float y = 0.0f) { return {x, y, decide::kFloorOriginZ}; }

// The bot stands here and looks east. The field goes on for 1360 units in front of it.
inline glm::vec3 botSpot() { return spot(-600.0f); }

// The spot `distance` units east of the bot.
inline glm::vec3 ahead(float distance) { return botSpot() + glm::vec3(distance, 0.0f, 0.0f); }

// --- A duel with characters ----------------------------------------------------------------------

inline p341::MatchConfig armedConfig(std::uint8_t botCharacter,
                                     std::uint8_t mateCharacter = p341::kNone) {
    p341::MatchConfig config = decide::plainConfig(kTeamSize);
    config.characters[kBot] = botCharacter;
    config.characters[kMate] = mateCharacter;
    config.characters[kMate2] = mateCharacter;
    return config;
}

inline p341::MatchConfig skillConfig(std::uint8_t botCharacter,
                                     std::uint8_t mateCharacter = p341::kNone) {
    p341::MatchConfig config = armedConfig(botCharacter, mateCharacter);
    config.skillsOn = true;
    return config;
}

// No shot of the bot kills an enemy: a shield with no effect does not expire. An enemy keeps its
// full health, and a hurt teammate keeps its health too.
inline void armourEnemies(p341::World &world) {
    for (int slot = kEnemy; slot < kEnemy + kTeamSize; ++slot) {
        shots::editPlayer(world, slot,
                          [](p341::PlayerState &player) { player.shield = kHugeShield; });
    }
}

inline void setHealth(p341::World &world, int slot, float health) {
    shots::editPlayer(world, slot, [health](p341::PlayerState &player) {
        player.health = static_cast<std::int32_t>(health);
    });
}

// The bot on `botSpot` with the view to the east. Every other player stands on its spawn point.
inline void setUp(Duel &duel) {
    armourEnemies(duel.world);
    duel.putBot(botSpot(), {.yaw = decide::kEast, .pitch = 0.0f});
}

// One loop with the command of the bot. Unlike `Duel::loop` it heals nobody.
inline void play(Duel &duel) { duel.loopWith(duel.cmdsWith(duel.cmd)); }

inline bool isDecisionCall(const Duel &duel) {
    return decide::isDecisionCall(duel.world, duel.slot);
}

// Loops with every player still, up to a call that is `callsBefore` calls before a decision call.
inline void loopToBeforeDecision(Duel &duel, int callsBefore) {
    const auto ticks = static_cast<std::uint64_t>(p341::kDecisionTicks);
    const auto isThere = [&] {
        return (duel.world.state().tick + static_cast<std::uint64_t>(duel.slot + callsBefore)) %
                   ticks ==
               0;
    };
    do {
        duel.loopStill();
    } while (!isThere());
}

// Only `skill` is ready, now and for the rest of the test.
inline void keepOnly(Duel &duel, const Skill &skill) {
    shots::editPlayer(duel.world, kBot, [&skill](p341::PlayerState &player) {
        player.cooldowns.fill(kLongTime);
        player.cooldowns[skill.index()] = 0;
    });
}

inline void requireSureLevel() { REQUIRE(p341::difficultyRow(kSureLevel).skillUse == 1.0f); }

// --- Commands ------------------------------------------------------------------------------------

inline bool presses(const Duel &duel, const Skill &skill) {
    return gunfight::holds(duel.cmd, skill.button());
}

inline bool pressesAny(const Duel &duel) {
    return (duel.cmd.buttons & skills::kAllSkillButtons) != 0;
}

// How far the last command turns the view of the bot, in degrees.
inline float turnOf(const Duel &duel) {
    return gunfight::turnSize(gunfight::viewOf(duel.player()), gunfight::viewOf(duel.cmd));
}

// How far the view of the last command is from the view to `point`.
inline float missOf(const Duel &duel, glm::vec3 point) {
    return gunfight::turnSize(gunfight::viewOf(duel.cmd), gunfight::viewTo(duel.player(), point));
}

inline bool isAt(const Duel &duel, glm::vec3 point) {
    return missOf(duel, point) <= gunfight::kAngleTolerance;
}

// The most degrees that one call may turn the view.
inline float turnLimit(int difficulty) {
    return (p341::difficultyRow(difficulty).turnSpeed * p341::kTickSeconds) +
           gunfight::kAngleTolerance;
}

} // namespace botskills
