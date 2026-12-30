#pragma once

#include "map/map.h"
#include "sim/game_event.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/world_state.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <span>

namespace p341 {

// The skill table and the skill mechanism (PLAN 14, ADR 6.9). A skill is a row of data. Code exists
// per delivery and per effect only.

enum class SkillCategory : uint8_t { Movement, Control, Protect };

// Where a skill goes. A ticket adds the deliveries of PLAN 14 that its skills use.
enum class SkillDelivery : uint8_t { Self, View, AimPoint, AimAlly, Cone };

// What a skill does. A ticket adds the effects of PLAN 14 that its skills use.
enum class SkillEffect : uint8_t {
    Impulse,
    GravityFactor,
    SlowArea,
    Knockback,
    Shield,
    HealOverTime,
};

// When a bot uses a skill (PLAN 9). A ticket adds the triggers that its skills use. `bots` reads
// it, and the simulation does not.
enum class BotTrigger : uint8_t {
    None,         // never. No skill of the table has it
    Engage,       // a visible enemy is `t1` to `t2` units away
    EnemyGroup,   // at least `t1` known enemies are within `t2` units of one of them
    CoverRetreat, // health is under `t1` and a visible enemy is within `t2` units
    AllyLow,      // a teammate in sight within `t2` units has health under `t1`
    FightStart,   // the bot starts a fight with an enemy within `t1` units
};

// How a skill looks and sounds (PLAN 10). The simulation does not read it.
enum class EffectKind : uint8_t { AreaVolume, Burst, Beam, Tint };

// One skill. A ticket adds the columns of PLAN 14 that it reads. A row has 0 in each of
// `range`, `radius`, `angle` and `amount` that its delivery and its effect do not use.
struct SkillRow {
    SkillCategory category;
    SkillDelivery delivery;
    SkillEffect effect;
    int32_t cooldownTicks;
    int32_t durationTicks; // 0: the effect happens at once
    float range;           // units from the eye of the user
    float radius;          // units, of an area
    float angle;           // degrees to each side of the view
    // Impulse and Knockback: units per second. GravityFactor and SlowArea: a factor. Shield and
    // HealOverTime: points, a whole number.
    float amount;
    BotTrigger botTrigger;
    float t1, t2; // the thresholds of `botTrigger`. `t2` is 0 when the trigger does not use it
    EffectKind effectKind;
    glm::vec3 colour; // of the effect and of the HUD icon. Each part is 0 to 1
};

inline constexpr int32_t kShieldCap = 50; // PLAN 8 [tune], a skill lifts no shield above it

// The skills. The ID of a skill is its index here.
std::span<const SkillRow> skillTable();

// The ID of the skill that `player` uses with the button of `category`. kNone: it has no character.
uint8_t skillOf(const PlayerState &player, SkillCategory category);

// The functions below are internal to `sim`: tests and other modules go through World.

// The factor of the gravity of the player. 1 with no effect.
float gravityFactor(const PlayerState &player);

// The factor of the wish speed of the player of `slot`: the smallest of all enemy slow areas that
// hold its origin. 1 with no such area.
float slowFactor(const WorldState &state, int slot);

// Ends the timed effects of a player that dies. Its areas stay.
void endEffects(PlayerState &player);

// Counts the cooldowns and the effects of the living players and the areas down by one tick, and
// gives the health of this tick. The round end stops a heal. It runs before the first player acts,
// so an effect lasts equally long on each slot.
void advanceSkills(WorldState &state);

// Uses each skill of the player of `slot` whose button goes down with this command, when every
// condition of PLAN 14 holds. The order is Movement, Control, Protect. Comes before the move and
// reads the buttons of the tick before from `lastButtons`. The caller makes sure that the player is
// active and alive.
void useSkills(const MapData &map, const MatchConfig &config, const UserCmd &cmd, int slot,
               WorldState &state, EventList &events);

} // namespace p341
