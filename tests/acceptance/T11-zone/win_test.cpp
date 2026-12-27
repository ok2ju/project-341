#include <doctest/doctest.h>

#include "zone.h"

#include <string>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace rounds;
using namespace zone;

// Criterion A3, decision 129 and the worry "the zone win comes one tick early or late". One
// player of the team is in the zone from the first Playing tick. `W` is kShortWin, so the win is
// on the tick with `roundTimer` `U + W`.
TEST_CASE("win: the first team to zoneWinTicks wins on the tick with roundTimer U plus W") {
    const int winTick = kUnlock + kShortWin;
    const MapData map = zoneMap(1);
    for (const int team : {kTeamA, kTeamB}) {
        CAPTURE(team);
        World world;
        loadWorld(world, map, zoneConfig(kShortWin));
        putIn(world, team == kTeamA ? kMover : kEnemy);

        BrokenTicks early;
        for (int timer = 1; timer < winTick; ++timer) {
            idle(world, 1);
            early.add(timer, world.state().phase != MatchPhase::Playing ||
                                 world.state().lastResult != RoundResult::None);
        }
        CAPTURE(early.firstTick);
        CHECK(early.count == 0);
        REQUIRE(world.state().roundTimer == winTick - 1);
        CHECK(world.state().zoneCounter == scoreOf(team, kShortWin - 1));
        CHECK(world.state().roundsWon == Score{0, 0});

        idle(world, 1);
        CHECK(world.state().roundTimer == winTick);
        CHECK(world.state().phase == MatchPhase::RoundEnd);
        CHECK(world.state().lastResult ==
              (team == kTeamA ? RoundResult::TeamA : RoundResult::TeamB));
        CHECK(world.state().roundsWon == scoreOf(team, 1));
        CHECK(world.state().zoneCounter == scoreOf(team, kShortWin));
        CHECK(phaseEvents(world) == "RoundEnd");
    }
}

// Criterion A3, the race. Both counters are close to `W` 4 and one player is alone in the zone.
TEST_CASE("win: with both counters below zoneWinTicks the team that reaches it first wins") {
    const MapData map = zoneMap(1);
    World world;
    loadWorld(world, map, zoneConfig(kShortWin));
    enterUnlockTick(world);
    restoreZone(world, kUnlock, {2, 3});

    SUBCASE("slot 0 alone in the zone: team A needs two ticks") {
        putIn(world, kMover);
        idle(world, 1);
        CHECK(world.state().zoneCounter == Score{3, 3});
        CHECK(world.state().phase == MatchPhase::Playing);
        CHECK(world.state().lastResult == RoundResult::None);
        idle(world, 1);
        CHECK(world.state().zoneCounter == Score{4, 3});
        CHECK(world.state().phase == MatchPhase::RoundEnd);
        CHECK(world.state().lastResult == RoundResult::TeamA);
        CHECK(world.state().roundsWon == Score{1, 0});
    }

    SUBCASE("slot 5 alone in the zone: team B needs one tick") {
        putIn(world, kEnemy);
        idle(world, 1);
        CHECK(world.state().zoneCounter == Score{2, 4});
        CHECK(world.state().phase == MatchPhase::RoundEnd);
        CHECK(world.state().lastResult == RoundResult::TeamB);
        CHECK(world.state().roundsWon == Score{0, 1});
    }
}

// Criterion R4 (PLAN 8) and the worry "the zone win comes in the wrong place of the result
// order". `W` is kShortWin. Each row restores a state in Playing and runs one tick.
TEST_CASE("win: the zone win stands after the dead teams and before the round limit") {
    const int limit = 9;
    struct Row {
        std::string name;
        int teamSize;
        int roundLimitTicks;
        int roundTimer; // before the tick
        Score zoneCounter;
        std::vector<int> in; // every other slot is on its spawn point
        std::vector<int> dead;
        RoundResult result;
        Score roundsWon;
    };
    const std::vector<Row> rows = {
        // The tick reaches the limit and brings the counter of team A to `W`. Team B has two
        // living players and team A has one.
        {"rule 3 before rule 4",
         2,
         limit,
         limit - 1,
         {kShortWin - 1, 0},
         {kMover},
         {kTeammate},
         RoundResult::TeamA,
         {1, 0}},
        {"control: the same state with nobody in the zone goes to rule 4",
         2,
         limit,
         limit - 1,
         {kShortWin - 1, 0},
         {},
         {kTeammate},
         RoundResult::TeamB,
         {0, 1}},
        {"rule 2 before rule 3",
         1,
         0,
         kUnlock,
         {0, kShortWin},
         {},
         {kEnemy},
         RoundResult::TeamA,
         {1, 0}},
        {"rule 1 before rule 3",
         1,
         0,
         kUnlock,
         {kShortWin, 0},
         {},
         {kMover, kEnemy},
         RoundResult::Draw,
         {0, 0}},
    };
    const MapData map = zoneMap(2);
    for (const Row &row : rows) {
        CAPTURE(row.name);
        MatchConfig config = zoneConfig(kShortWin);
        config.teamSize = row.teamSize;
        config.roundLimitTicks = row.roundLimitTicks;
        World world;
        loadWorld(world, map, config);
        enterPlaying(world);
        restoreZone(world, row.roundTimer, row.zoneCounter);
        for (const int slot : row.in) {
            putIn(world, slot);
        }
        for (const int slot : row.dead) {
            kill(world, slot);
        }

        idle(world, 1);
        CHECK(world.state().lastResult == row.result);
        CHECK(world.state().phase == MatchPhase::RoundEnd);
        CHECK(world.state().roundsWon == row.roundsWon);
    }
}
