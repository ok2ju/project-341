#pragma once

// Helpers for the tests of T20: a bot with the BotTeam of its team, one loop of plan.md, the
// beliefs as values and as text, the view angle and the sight ray that the Interface names, and
// the ways to a round start. The maps, the player helpers, the round helpers and the shot helpers
// come from the folders of T06, T07, T10 and T12 (plan.md, Interface, "Helpers").
//
// No test here uses the command that `think` returns: T21 and T22 change it. A test sends its own
// commands, and `holdStill` keeps the view of a player, because an empty command has yaw 0 and
// turns it.

#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/bot_team.h"
#include "bots/nav_graph.h"
#include "bots/perception.h"
#include "map/map.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/trace.h"
#include "sim/user_cmd.h"
#include "sim/view.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "acceptance/T06-player-movement/fixture_maps.h"
#include "acceptance/T07-player-collision/players.h"
#include "acceptance/T10-teams-spawns-and-rounds/rounds.h"
#include "acceptance/T12-base-weapon-and-damage/shots.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace senses {

// The slots of plan.md: slot 0 is the bot and slot 5 is the enemy. With teamSize 2, slot 1 is the
// teammate of the bot and slot 6 is a second enemy.
inline constexpr int kBot = 0;
inline constexpr int kMate = 1;
inline constexpr int kEnemy = 5;
inline constexpr int kEnemy2 = 6;

inline constexpr std::uint64_t kSeed = 341;
inline constexpr int kDifficulty = 3; // the default of PLAN 9. T20 does not read it
inline constexpr int kNoHuman = -1;

// "A test allows 0.01 for float error" (plan.md, Interface).
inline constexpr float kFloatError = 0.01f;

inline p341::MatchConfig twoPerTeam() {
    p341::MatchConfig config = p341::neutralMatchConfig();
    config.teamSize = 2; // slots 0, 1, 5 and 6 are active
    return config;
}

// --- The bot -------------------------------------------------------------------------------------

// T20 does not read the graph. A test passes an empty one.
inline const p341::NavGraph &noGraph() {
    static const p341::NavGraph graph;
    return graph;
}

// The bot of `slot` and the BotTeam of its team, both after `reset`.
struct Mind {
    p341::BotTeam team;
    p341::Bot bot;

    explicit Mind(int slot = kBot, std::uint64_t seed = kSeed) {
        team.reset(p341::teamOf(slot), kDifficulty, seed, kNoHuman);
        bot.reset(slot, seed);
    }
};

// The BotTeam of each team, both after `reset`.
struct Teams {
    p341::BotTeam a;
    p341::BotTeam b;

    Teams() {
        a.reset(rounds::kTeamA, kDifficulty, kSeed, kNoHuman);
        b.reset(rounds::kTeamB, kDifficulty, kSeed, kNoHuman);
    }
};

// --- Commands ------------------------------------------------------------------------------------

// The command that keeps the view and the crouch of the player of `slot` and does nothing else.
inline p341::UserCmd holdStill(const p341::World &world, int slot) {
    const p341::PlayerState &player = players::playerOf(world, slot);
    p341::UserCmd cmd{};
    cmd.yaw = player.yaw;
    cmd.pitch = player.pitch;
    cmd.buttons = player.crouched ? p341::kButtonCrouch : std::uint16_t{0};
    return cmd;
}

// `holdStill` for every slot.
inline players::Commands holdStill(const p341::World &world) {
    players::Commands cmds{};
    for (int slot = 0; slot < p341::kMaxPlayers; ++slot) {
        cmds[static_cast<std::size_t>(slot)] = holdStill(world, slot);
    }
    return cmds;
}

// The command of `slot` in `cmds`.
inline p341::UserCmd &cmdOf(players::Commands &cmds, int slot) {
    return cmds[static_cast<std::size_t>(slot)];
}

// `holdStill` for every slot but `slot`, which gets `cmd`.
inline players::Commands holdStillBut(const p341::World &world, int slot,
                                      const p341::UserCmd &cmd) {
    players::Commands cmds = holdStill(world);
    cmdOf(cmds, slot) = cmd;
    return cmds;
}

// --- The loop ------------------------------------------------------------------------------------

// The second half of one loop of plan.md: the update of the team, then the think of the bot. Both
// read the state and the events of the last tick.
inline void sense(const p341::World &world, Mind &mind) {
    mind.team.update(world, noGraph());
    static_cast<void>(mind.bot.think(world, noGraph(), mind.team));
}

// One loop of plan.md: the tick, the update, the think.
inline void loop(p341::World &world, const players::Commands &cmds, Mind &mind) {
    world.tick(cmds);
    sense(world, mind);
}

// One loop in which every player holds still.
inline void loop(p341::World &world, Mind &mind) { loop(world, holdStill(world), mind); }

// One tick and the update of both teams.
inline void update(p341::World &world, const players::Commands &cmds, Teams &teams) {
    world.tick(cmds);
    teams.a.update(world, noGraph());
    teams.b.update(world, noGraph());
}

// --- Players -------------------------------------------------------------------------------------

inline void look(p341::World &world, int slot, float yaw, float pitch = 0.0f) {
    shots::editPlayer(world, slot, [yaw, pitch](p341::PlayerState &player) {
        player.yaw = yaw;
        player.pitch = pitch;
    });
}

// The player of `slot` at rest on the floor at `origin`, with the view `yaw` and `pitch`.
inline void placeLooking(p341::World &world, int slot, glm::vec3 origin, float yaw,
                         float pitch = 0.0f) {
    players::placeOnGround(world, slot, origin);
    look(world, slot, yaw, pitch);
}

inline float distanceBetween(const p341::World &world, int slot, int other) {
    return glm::distance(players::playerOf(world, slot).origin,
                         players::playerOf(world, other).origin);
}

// The angle of the sight rule, in degrees: between the view direction of `slot` and the line from
// its eye to the origin of `target`. It is a 3D angle (owner answer 1).
inline float viewAngle(const p341::World &world, int slot, int target) {
    const p341::PlayerState &player = players::playerOf(world, slot);
    const glm::vec3 way =
        glm::normalize(players::playerOf(world, target).origin - shots::eyeOf(player));
    const float cosine = glm::dot(p341::viewForward(player.yaw, player.pitch), way);
    return glm::degrees(std::acos(std::clamp(cosine, -1.0f, 1.0f)));
}

// The ray of the sight rule: from the eye of `slot` to `point`, against the map only.
inline bool hasClearRay(const p341::World &world, int slot, glm::vec3 point) {
    const p341::Trace trace = p341::traceBox(world.map(), shots::eyeOf(world, slot), point,
                                             glm::vec3(0.0f), glm::vec3(0.0f));
    return trace.fraction == 1.0f;
}

// The ray from the eye of `slot` to the origin of `target`.
inline bool hasClearRay(const p341::World &world, int slot, int target) {
    return hasClearRay(world, slot, players::playerOf(world, target).origin);
}

// --- Events --------------------------------------------------------------------------------------

inline bool hasEvent(const p341::World &world, p341::EventType type, int slot) {
    return players::eventCount(world, type, slot) > 0;
}

// The events of the last tick that a bot can hear and that are about `slot`.
inline int soundCount(const p341::World &world, int slot) {
    int count = 0;
    for (const p341::GameEvent &event : world.events()) {
        if (event.player == slot && p341::hearingRadius(event.type) > 0.0f) {
            ++count;
        }
    }
    return count;
}

// A Damage event of the last tick with the victim `victim` and the attacker `attacker`.
inline bool hasDamage(const p341::World &world, int victim, int attacker) {
    return std::ranges::any_of(world.events(), [&](const p341::GameEvent &event) {
        return event.type == p341::EventType::Damage && event.player == victim &&
               event.other == attacker;
    });
}

// The round-start event of plan.md, Interface: a MatchPhase event with `param` Freeze, or with
// `param` Playing when the config has no freeze.
inline bool hasRoundStart(const p341::World &world) {
    const bool hasFreeze = !world.config().solo && world.config().freezeTicks != 0;
    const p341::MatchPhase start = hasFreeze ? p341::MatchPhase::Freeze : p341::MatchPhase::Playing;
    return std::ranges::any_of(world.events(), [&](const p341::GameEvent &event) {
        return event.type == p341::EventType::MatchPhase &&
               event.param == static_cast<std::uint8_t>(start);
    });
}

// --- Beliefs -------------------------------------------------------------------------------------

inline const char *name(p341::BeliefSource source) {
    return source == p341::BeliefSource::Seen ? "Seen" : "Heard";
}

// The beliefs of `bot` as text: "5 Seen age 0 at 128 0 24; 6 Heard age 3 at 100 64 24".
inline std::string text(const p341::Bot &bot) {
    std::string result;
    for (const p341::Belief &belief : bot.beliefs()) {
        result += result.empty() ? "" : "; ";
        result += std::to_string(int{belief.slot}) + " " + name(belief.source) + " age " +
                  std::to_string(belief.age) + " at " + movement::vec(belief.position);
    }
    return result.empty() ? "no belief" : result;
}

// The belief of `bot` about `slot`, as a copy.
inline std::optional<p341::Belief> beliefAbout(const p341::Bot &bot, int slot) {
    for (const p341::Belief &belief : bot.beliefs()) {
        if (belief.slot == slot) {
            return belief;
        }
    }
    return std::nullopt;
}

// The belief that a sight in the last call gives: `Seen`, age 0, at the origin of `slot` in the
// state.
inline bool seesNow(const p341::World &world, const p341::Bot &bot, int slot) {
    const std::optional<p341::Belief> belief = beliefAbout(bot, slot);
    return belief && belief->source == p341::BeliefSource::Seen && belief->age == 0 &&
           belief->position == players::playerOf(world, slot).origin;
}

// The belief that a sound in the last call gives: `Heard`, age 0, at the height of the origin of
// `slot` in the state and at most kHearingError from it.
inline bool hearsNow(const p341::World &world, const p341::Bot &bot, int slot) {
    const std::optional<p341::Belief> belief = beliefAbout(bot, slot);
    const glm::vec3 origin = players::playerOf(world, slot).origin;
    return belief && belief->source == p341::BeliefSource::Heard && belief->age == 0 &&
           belief->position.z == origin.z &&
           glm::distance(belief->position, origin) <= p341::kHearingError + kFloatError;
}

// True when a belief of `bot` names a slot of `team`.
inline bool namesTeam(const p341::Bot &bot, int team) {
    return std::ranges::any_of(bot.beliefs(), [&](const p341::Belief &belief) {
        return p341::teamOf(belief.slot) == team;
    });
}

// Every field of every belief is equal, in the same order.
inline bool sameBeliefs(const p341::Bot &first, const p341::Bot &second) {
    return std::ranges::equal(first.beliefs(), second.beliefs(),
                              [](const p341::Belief &a, const p341::Belief &b) {
                                  return a.slot == b.slot && a.source == b.source &&
                                         a.age == b.age && a.position == b.position;
                              });
}

// --- A sound out of view -------------------------------------------------------------------------

// The scene of A3 and R7 on `shots::arena`: the bot looks away from the enemy, which stands still
// 256 units behind it and fires away from the bot. So the bot hears every shot and sees nothing.
inline void placeShooterBehind(p341::World &world) {
    placeLooking(world, kBot, shots::kShooterSpot, 180.0f);
    placeLooking(world, kEnemy, shots::kTargetSpot, 0.0f);
}

inline players::Commands shooterBehindCmds(const p341::World &world) {
    return holdStillBut(world, kEnemy, shots::fireAlong(0.0f));
}

// --- A hit ---------------------------------------------------------------------------------------

// The commands of one tick in which `attacker` fires at the body of `victim` and every other
// player holds still.
inline players::Commands hitCmds(const p341::World &world, int attacker, int victim) {
    const glm::vec3 point = shots::targetPoint(world, victim, p341::HitZone::Body);
    return holdStillBut(world, attacker, shots::shotCmd(world, attacker, point));
}

// --- Round starts --------------------------------------------------------------------------------

// The three ways to a round start (A4, R6). A new round comes with no death: the round limit ends
// the round as a draw, so the bot and its enemy live on both sides of the round start.
struct RoundStartRow {
    const char *name;
    int freezeTicks;
    bool isLoad; // `World::load` instead of a new round
};

inline constexpr int kFreezeTicks = 10; // long enough to lose sight of an enemy in the freeze
inline constexpr int kRoundLimit = 20;  // Playing ticks of a round
inline constexpr int kLoadCall = 10;    // the call that starts with `World::load`
// The most calls up to the round start of a row. It is far under kMemoryTicks and kFightTicks, so
// no belief and no fight ends by its time first.
inline constexpr int kMostRoundCalls = kRoundLimit + rounds::kRoundEnd + 10;
static_assert(kMostRoundCalls < p341::kMemoryTicks);
static_assert(kMostRoundCalls < p341::kFightTicks);

inline std::vector<RoundStartRow> roundStartRows() {
    return {
        {"a new round with a freeze", kFreezeTicks, false},
        {"a new round with no freeze", 0, false},
        {"the first tick after load", 0, true},
    };
}

inline p341::MatchConfig roundStartConfig(const RoundStartRow &row) {
    p341::MatchConfig config = p341::neutralMatchConfig();
    config.freezeTicks = row.freezeTicks;
    config.roundLimitTicks = row.isLoad ? 0 : kRoundLimit;
    config.roundEndTicks = rounds::kRoundEnd;
    return config;
}

} // namespace senses
