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
enum class SkillDelivery : uint8_t {
    Self,
    View,
    AimPoint,
    AimAlly,
    Cone,
    Up,
    Back,
    AroundSelf,
    Move,
    Line, // a strip from the user along the yaw
};

// What a skill does. A ticket adds the effects of PLAN 14 that its skills use.
enum class SkillEffect : uint8_t {
    Impulse,
    GravityFactor,
    SlowArea,
    Knockback,
    Shield,
    HealOverTime,
    Tether,
    SpeedFactor,
    VisionCloud,
    Pull,
    SlowTrigger,
    DamageReduction,
    AirFactor,
    Teleport,
    KnockbackTrigger,
};

// When a bot uses a skill (PLAN 9). A ticket adds the triggers that its skills use. `bots` reads
// it, and the simulation does not.
enum class BotTrigger : uint8_t {
    None,         // never. No skill of the table has it
    Engage,       // a visible enemy is `t1` to `t2` units away
    EnemyGroup,   // at least `t1` known enemies, for `Cone` visible ones, are within `t2` units of
                  // one of them
    CoverRetreat, // health is under `t1` and a visible enemy is within `t2` units
    AllyLow,      // a teammate in sight within `t2` units has health under `t1`
    FightStart,   // the bot starts a fight with an enemy within `t1` units
    Traverse,     // no enemy is known, the path is longer than `t1` and free for `t2` units. For
                  // `AimAlly`: a teammate in sight is `t2` units nearer to its end
    Escape,       // health is under `t1` and an enemy is visible. For `AimPoint` the way back is
                  // free for `t2` units, and for `AimAlly` a teammate in sight is `t2` units away
    ZoneDeny,     // the enemy holds the zone, whose centre is within `t1` units
    AllyInFight,  // a teammate in sight within `t1` units is in a fight
    SelfLow,      // health is under `t1`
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
    int32_t durationTicks; // 0: the effect happens at once. A trigger: how long it waits
    int32_t triggerTicks;  // SlowTrigger only: how long the slow lasts
    float range;           // units from the eye of the user. Line and Back: from its origin
    float radius;          // units, of an area. Line: to each side of the strip, up and down
    float angle;           // degrees to each side of the view
    // Impulse, Knockback, KnockbackTrigger, Pull and Tether: units per second. GravityFactor,
    // SpeedFactor, AirFactor, SlowArea and SlowTrigger: a factor. DamageReduction: the share of the
    // damage that it takes away. Shield and HealOverTime: points, a whole number.
    float amount;
    BotTrigger botTrigger;
    float t1, t2; // the thresholds of `botTrigger`. `t2` is 0 when the trigger does not use it
    EffectKind effectKind;
    glm::vec3 colour; // of the effect and of the HUD icon. Each part is 0 to 1
};

inline constexpr int32_t kShieldCap = 50; // PLAN 8 [tune], a skill lifts no shield above it
// [tune], units. A tether ends this near to its point. It is a little more than the corner of the
// player box, so the user arrives at each wall, floor and ceiling.
inline constexpr float kTetherArriveDistance = 48.0f;
// A push or a pull acts on the origin of a player raised by this much (PLAN 8, 14).
inline constexpr float kPushHeight = 24.0f;
// From an aim point to the origin of a player that teleports there: its feet are on the point.
inline constexpr float kTeleportRise = 24.0f;

// The skills. The ID of a skill is its index here.
std::span<const SkillRow> skillTable();

// The ID of the skill that `player` uses with the button of `category`. kNone: it has no character.
uint8_t skillOf(const PlayerState &player, SkillCategory category);

// True when a vision cloud blocks the line between the two points. Both ends count, and a cloud
// behind an end does not. It holds for both teams.
bool isCloudBetween(const WorldState &state, glm::vec3 from, glm::vec3 to);

// The functions below are internal to `sim`: tests and other modules go through World.

// The factor of the gravity of the player. 1 with no effect.
float gravityFactor(const PlayerState &player);

// The factor of the max speed of the player. 1 with no effect.
float speedFactor(const PlayerState &player);

// The factor of the air acceleration of the player. 1 with no effect.
float airFactor(const PlayerState &player);

// The factor of the wish speed of the player of `slot`: the smallest of the slow of a trigger on it
// and of all enemy slow areas, spheres and strips, that hold its origin. 1 with no slow.
float slowFactor(const WorldState &state, int slot);

// The tether of the player before its move: it ends near its point, or it sets the velocity.
void pullTether(PlayerState &player);

// Damage step 4 of PLAN 8: `damage` after the damage reduction of the player.
int32_t reducedDamage(const PlayerState &player, int32_t damage);

// Ends the timed effects of a player that dies. Its areas stay.
void endEffects(PlayerState &player);

// Counts the cooldowns and the effects of the living players and the areas down by one tick, and
// gives the health of this tick. The round end stops a heal. Then the waiting triggers fire. It
// runs before the first player acts, so an effect lasts equally long on each slot.
void advanceSkills(WorldState &state);

// Uses each skill of the player of `slot` whose button goes down with this command, when every
// condition of PLAN 14 holds. The order is Movement, Control, Protect, and each one starts where
// the one before left the user. Comes before the move and reads the buttons of the tick before from
// `lastButtons`. The caller makes sure that the player is active and alive.
void useSkills(const MapData &map, const MatchConfig &config, const UserCmd &cmd, int slot,
               WorldState &state, EventList &events);

} // namespace p341
