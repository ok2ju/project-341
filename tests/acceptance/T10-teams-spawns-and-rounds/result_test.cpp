#include <doctest/doctest.h>

#include "rounds.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace rounds;

namespace {

// Test inputs for `roundLimitTicks` (`L` of plan.md).
const int kLimit = 5;
const int kQuietTicks = 50;

// The two active players of one team in a round-limit row.
struct TeamRow {
    std::array<bool, 2> alive;
    std::array<std::int32_t, 2> health;
    std::int32_t zoneCounter;
};

void setTeam(WorldState &state, int team, const TeamRow &row) {
    for (std::size_t i = 0; i < row.alive.size(); ++i) {
        PlayerState &player = state.players[static_cast<std::size_t>(team * kMaxTeamSize) + i];
        player.alive = row.alive[i];
        player.health = row.health[i];
    }
    state.zoneCounter[static_cast<std::size_t>(team)] = row.zoneCounter;
}

// teamSize 2 in Playing with `roundTimer` set. Team A leads on the zone counter only.
void loadAtRoundTimer(World &world, const MapData &map, int roundLimitTicks, int roundTimer) {
    MatchConfig config = neutralMatchConfig();
    config.teamSize = 2;
    config.roundLimitTicks = roundLimitTicks;
    loadWorld(world, map, config);
    enterPlaying(world);
    WorldState state = world.state();
    state.roundTimer = roundTimer;
    state.zoneCounter = {3, 2};
    world.restoreState(state);
}

} // namespace

// Criterion A1 P7, rule 1 of the result order.
TEST_CASE("result: a tick that ends with no living player on both teams is a draw") {
    const MapData map = spawnCountMap(2, 2);
    World world;
    loadWorld(world, map, neutralMatchConfig());
    enterPlaying(world);

    killTeam(world, kTeamA);
    killTeam(world, kTeamB);
    idle(world, 1);
    CHECK(world.state().lastResult == RoundResult::Draw);
    CHECK(world.state().phase == MatchPhase::RoundEnd);
    CHECK(world.state().phaseTimer == 0);
    CHECK(world.state().roundsWon == Score{0, 0});
}

// Criterion A1 P8, rule 2 of the result order.
TEST_CASE("result: a team with no living player loses the round and the other team gets a point") {
    struct Row {
        const char *name;
        int teamSize;
        std::vector<int> dead;
        RoundResult result;
        MatchPhase phase;
        Score roundsWon;
    };
    const std::vector<Row> rows = {
        {"team B is dead", 1, {5}, RoundResult::TeamA, MatchPhase::RoundEnd, {1, 0}},
        {"team A is dead", 1, {0}, RoundResult::TeamB, MatchPhase::RoundEnd, {0, 1}},
        {"both players of team B are dead",
         2,
         {5, 6},
         RoundResult::TeamA,
         MatchPhase::RoundEnd,
         {1, 0}},
        {"one dead player per team", 2, {1, 6}, RoundResult::None, MatchPhase::Playing, {0, 0}},
    };
    const MapData map = spawnCountMap(2, 2);
    for (const Row &row : rows) {
        CAPTURE(row.name);
        MatchConfig config = neutralMatchConfig();
        config.teamSize = row.teamSize;
        World world;
        loadWorld(world, map, config);
        enterPlaying(world);

        for (const int slot : row.dead) {
            kill(world, slot);
        }
        idle(world, 1);
        CHECK(world.state().lastResult == row.result);
        CHECK(world.state().phase == row.phase);
        CHECK(world.state().roundsWon == row.roundsWon);
    }
}

// Criterion A1 P9 and the worry "a round result is decided outside Playing".
TEST_CASE("result: a tick in Freeze or in RoundEnd decides nothing") {
    const MapData map = spawnCountMap(2, 2);
    MatchConfig config = neutralMatchConfig();
    config.freezeTicks = kFreeze;
    config.roundEndTicks = kRoundEnd;
    World world;
    loadWorld(world, map, config);

    SUBCASE("Freeze") {
        killTeam(world, kTeamB);
        for (int tick = 1; tick <= kFreeze; ++tick) {
            CAPTURE(tick);
            idle(world, 1);
            REQUIRE(world.state().phase == MatchPhase::Freeze);
            CHECK(world.state().roundsWon == Score{0, 0});
            CHECK(world.state().lastResult == RoundResult::None);
        }
        // The same players decide the round on the first Playing tick.
        idle(world, 1);
        CHECK(world.state().lastResult == RoundResult::TeamA);
        CHECK(world.state().roundsWon == Score{1, 0});
    }

    SUBCASE("RoundEnd") {
        enterPlaying(world);
        winRound(world, kTeamB);
        REQUIRE(world.state().roundsWon == Score{0, 1});
        // In Playing these players would give team A a point.
        setTeamAlive(world, kTeamA, true);
        killTeam(world, kTeamB);
        for (int tick = 1; tick <= kRoundEnd; ++tick) {
            CAPTURE(tick);
            idle(world, 1);
            REQUIRE(world.state().phase == MatchPhase::RoundEnd);
            CHECK(world.state().roundsWon == Score{0, 1});
            CHECK(world.state().lastResult == RoundResult::TeamB);
        }
    }
}

// Criterion A2, rule 4 of the result order (PLAN 8) and the worry "a round result is decided in
// the wrong order". In each row the first team wins, or the round is a draw. Each row runs with
// team A and with team B as the first team.
TEST_CASE(
    "result: at the round limit more living players win and then more health and then the zone") {
    struct Row {
        const char *name;
        TeamRow first;
        TeamRow second;
        bool isDraw;
    };
    const std::int32_t full = kFullHealth;
    const std::vector<Row> rows = {
        {"more living players beat more health and a higher zone counter",
         {{true, true}, {10, 10}, 0},
         {{true, false}, {full, 0}, 9},
         false},
        {"more health beats a higher zone counter",
         {{true, true}, {full, 50}, 0},
         {{true, true}, {full, 40}, 9},
         false},
        {"the health of a dead player does not count",
         {{true, false}, {70, 0}, 0},
         {{true, false}, {60, full}, 0},
         false},
        {"equal players and health: the higher zone counter wins",
         {{true, true}, {full, full}, 3},
         {{true, true}, {full, full}, 2},
         false},
        {"all equal", {{true, true}, {full, full}, 2}, {{true, true}, {full, full}, 2}, true},
    };
    const MapData map = spawnCountMap(2, 2);
    for (const Row &row : rows) {
        for (const int firstTeam : {kTeamA, kTeamB}) {
            CAPTURE(row.name);
            CAPTURE(firstTeam);
            World world;
            loadAtRoundTimer(world, map, kLimit, kLimit - 1);
            WorldState state = world.state();
            setTeam(state, firstTeam, row.first);
            setTeam(state, 1 - firstTeam, row.second);
            world.restoreState(state);

            idle(world, 1);
            RoundResult result = firstTeam == kTeamA ? RoundResult::TeamA : RoundResult::TeamB;
            Score roundsWon{0, 0};
            if (row.isDraw) {
                result = RoundResult::Draw;
            } else {
                roundsWon[static_cast<std::size_t>(firstTeam)] = 1;
            }
            CHECK(world.state().lastResult == result);
            CHECK(world.state().phase == MatchPhase::RoundEnd);
            CHECK(world.state().roundsWon == roundsWon);
        }
    }
}

// Criterion A2, the last two lines: when the limit decides.
TEST_CASE("result: the round limit decides on the tick that brings roundTimer to roundLimitTicks") {
    const MapData map = spawnCountMap(2, 2);
    World world;

    SUBCASE("roundTimer 3 with a limit of 5: the second tick decides") {
        loadAtRoundTimer(world, map, kLimit, kLimit - 2);
        idle(world, 1);
        CHECK(world.state().phase == MatchPhase::Playing);
        CHECK(world.state().lastResult == RoundResult::None);
        idle(world, 1);
        CHECK(world.state().phase == MatchPhase::RoundEnd);
        CHECK(world.state().lastResult == RoundResult::TeamA);
        CHECK(world.state().roundsWon == Score{1, 0});
    }

    SUBCASE("a limit of 0: no tick decides") {
        loadAtRoundTimer(world, map, 0, kLimit - 1);
        BrokenTicks decided;
        for (int tick = 1; tick <= kQuietTicks; ++tick) {
            idle(world, 1);
            decided.add(tick, world.state().phase != MatchPhase::Playing ||
                                  world.state().lastResult != RoundResult::None);
        }
        CAPTURE(decided.firstTick);
        CHECK(decided.count == 0);
        CHECK(world.state().roundsWon == Score{0, 0});
    }
}

// Criterion A5, choice 5 and the worry "a draw gives a point or moves the side swap".
TEST_CASE("result: a draw gives no point and does not count for the side swap") {
    const MapData map = spawnCountMap(2, 2);
    MatchConfig config = neutralMatchConfig();
    config.roundEndTicks = kRoundEnd;
    World world;

    SUBCASE("roundsToWin 2: a draw before the swap and a draw after it") {
        config.roundsToWin = 2;
        loadWorld(world, map, config);
        enterPlaying(world);

        drawRound(world);
        CHECK(world.state().roundsWon == Score{0, 0});
        idle(world, kRoundEnd);
        idle(world, 1); // the first tick of round 2
        CHECK(world.state().phase == MatchPhase::Playing);
        CHECK(playerOf(world, kMover).alive);
        CHECK(playerOf(world, kEnemy).alive);
        CHECK(world.state().sideOfTeamA == 0);

        // The first point brings the swap.
        playRound(world, kTeamA);
        idle(world, 1); // the first tick of round 3
        CHECK(world.state().roundsWon == Score{1, 0});
        CHECK(world.state().sideOfTeamA == 1);

        // A draw after the swap does not swap back.
        drawRound(world);
        idle(world, kRoundEnd);
        idle(world, 1); // the first tick of round 4
        CHECK(world.state().phase == MatchPhase::Playing);
        CHECK(world.state().roundsWon == Score{1, 0});
        CHECK(world.state().sideOfTeamA == 1);
    }

    SUBCASE("roundsToWin 1: the score sum already equals roundsToWin - 1") {
        config.roundsToWin = 1;
        loadWorld(world, map, config);
        enterPlaying(world);

        drawRound(world);
        idle(world, kRoundEnd);
        idle(world, 1); // the first tick of round 2
        CHECK(world.state().phase == MatchPhase::Playing);
        CHECK(world.state().roundsWon == Score{0, 0});
        CHECK(world.state().sideOfTeamA == 0);
    }
}
