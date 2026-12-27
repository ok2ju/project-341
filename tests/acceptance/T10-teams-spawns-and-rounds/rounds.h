#pragma once

// Helpers for the tests of T10: kill a team through restoreState, run the ticks of a round, name
// the spawn point of a slot and read the MatchPhase events. The map text and the player helpers
// come from the locked folders of T06 and T07 (choice 8 of plan.md).

#include <doctest/doctest.h>

#include "map/map.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "acceptance/T06-player-movement/fixture_maps.h"
#include "acceptance/T07-player-collision/players.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <ostream>
#include <string>
#include <type_traits>

namespace rounds {

inline constexpr int kTeamA = 0;
inline constexpr int kTeamB = 1;

// Test inputs for `freezeTicks` and `roundEndTicks` (`F` and `E` of plan.md). Short phases keep a
// test at a few ticks.
inline constexpr int kFreeze = 3;
inline constexpr int kRoundEnd = 3;

// `roundsWon` or `zoneCounter`: team A, team B.
using Score = std::array<std::int32_t, p341::kTeamCount>;

inline const char *name(p341::MatchPhase phase) {
    switch (phase) {
    case p341::MatchPhase::Freeze:
        return "Freeze";
    case p341::MatchPhase::Playing:
        return "Playing";
    case p341::MatchPhase::RoundEnd:
        return "RoundEnd";
    case p341::MatchPhase::MatchEnd:
        return "MatchEnd";
    }
    return "?";
}

inline const char *name(p341::RoundResult result) {
    switch (result) {
    case p341::RoundResult::None:
        return "None";
    case p341::RoundResult::TeamA:
        return "TeamA";
    case p341::RoundResult::TeamB:
        return "TeamB";
    case p341::RoundResult::Draw:
        return "Draw";
    }
    return "?";
}

} // namespace rounds

// doctest prints a phase, a result and a score by name in a failed check. These stand before
// the first check of this header, so that every check sees them.
namespace p341 {

inline std::ostream &operator<<(std::ostream &out, MatchPhase phase) {
    return out << rounds::name(phase);
}

inline std::ostream &operator<<(std::ostream &out, RoundResult result) {
    return out << rounds::name(result);
}

} // namespace p341

namespace doctest {

template <> struct StringMaker<rounds::Score> {
    static String convert(const rounds::Score &score) {
        return (std::to_string(score[0]) + ", " + std::to_string(score[1])).c_str();
    }
};

} // namespace doctest

namespace rounds {

// True when two values have the same bytes. The state has no padding (ADR 6.6).
template <typename T> bool sameBytes(const T &a, const T &b) {
    static_assert(std::is_trivially_copyable_v<T>);
    return std::memcmp(&a, &b, sizeof(T)) == 0;
}

// --- Players -------------------------------------------------------------------------------------

// The active slots are the first `teamSize` slots of each team.
inline bool isActiveSlot(const p341::MatchConfig &config, int slot) {
    return slot % p341::kMaxTeamSize < config.teamSize;
}

// Sets `alive` of each active player of `team`.
inline void setTeamAlive(p341::World &world, int team, bool alive) {
    p341::WorldState state = world.state();
    for (int slot = 0; slot < p341::kMaxPlayers; ++slot) {
        p341::PlayerState &player = state.players[static_cast<std::size_t>(slot)];
        if (player.active && p341::teamOf(slot) == team) {
            player.alive = alive;
        }
    }
    world.restoreState(state);
}

inline void killTeam(p341::World &world, int team) { setTeamAlive(world, team, false); }

// The spawn point `index` of `side`, counted in file order (PLAN 7).
inline const p341::SpawnPoint &spawnOf(const p341::MapData &map, int side, int index) {
    const p341::SpawnPoint *found = nullptr;
    int seen = 0;
    for (const p341::SpawnPoint &spawn : map.spawns) {
        if (spawn.side != side) {
            continue;
        }
        if (seen == index) {
            found = &spawn;
        }
        ++seen;
    }
    REQUIRE(found != nullptr);
    return *found;
}

// Where `slot` stands at a round start: team A on side `sideOfTeamA`, team B on the other side,
// spawn index `slot % kMaxTeamSize`.
inline glm::vec3 spawnOrigin(const p341::MapData &map, int slot, int sideOfTeamA) {
    const int side = p341::teamOf(slot) == kTeamA ? sideOfTeamA : 1 - sideOfTeamA;
    return spawnOf(map, side, slot % p341::kMaxTeamSize).origin;
}

// --- Ticks ---------------------------------------------------------------------------------------

// One tick with `cmd` for every slot.
inline void advanceAll(p341::World &world, const p341::UserCmd &cmd) {
    players::Commands cmds;
    cmds.fill(cmd);
    world.tick(cmds);
}

// `ticks` ticks with empty commands.
inline void idle(p341::World &world, int ticks) {
    for (int i = 0; i < ticks; ++i) {
        players::advance(world);
    }
}

// Runs empty ticks up to the first Playing tick of the round: the rest of RoundEnd is over, so
// this is the first tick of the round and its freeze. It does nothing in Playing. The tests of the
// phase lengths count their ticks by hand instead.
inline void enterPlaying(p341::World &world) {
    const int most = world.config().freezeTicks + 1;
    for (int i = 0; i < most && world.state().phase != p341::MatchPhase::Playing; ++i) {
        idle(world, 1);
    }
    REQUIRE(world.state().phase == p341::MatchPhase::Playing);
}

// "A wins" of plan.md: no player of the other team is alive, then one tick. This tick is the
// result tick.
inline void winRound(p341::World &world, int winner) {
    REQUIRE(world.state().phase == p341::MatchPhase::Playing);
    killTeam(world, 1 - winner);
    idle(world, 1);
}

// A draw by rule 1: no player is alive, then one tick.
inline void drawRound(p341::World &world) {
    REQUIRE(world.state().phase == p341::MatchPhase::Playing);
    killTeam(world, kTeamA);
    killTeam(world, kTeamB);
    idle(world, 1);
}

// A whole round that `winner` wins, up to its last RoundEnd tick. The next tick is the first tick
// of the next round, or the first MatchEnd tick.
inline void playRound(p341::World &world, int winner) {
    enterPlaying(world);
    winRound(world, winner);
    idle(world, world.config().roundEndTicks);
}

// --- Events --------------------------------------------------------------------------------------

// The MatchPhase events of the last tick as text: "" for none, "Freeze" for one, "Freeze Playing"
// for two. An event with a field that the Interface does not allow gets a "!" after its name.
inline std::string phaseEvents(const p341::World &world) {
    std::string text;
    for (const p341::GameEvent &event : world.events()) {
        if (event.type != p341::EventType::MatchPhase) {
            continue;
        }
        const bool isClean = event.player == p341::kNone && event.other == p341::kNone &&
                             event.zone == p341::HitZone::None && event.amount == 0.0f &&
                             event.pos == glm::vec3(0.0f) && event.pos2 == glm::vec3(0.0f);
        text += text.empty() ? "" : " ";
        text += name(static_cast<p341::MatchPhase>(event.param));
        text += isClean ? "" : "!";
    }
    return text;
}

} // namespace rounds
