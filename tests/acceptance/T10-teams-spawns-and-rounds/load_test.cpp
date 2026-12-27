#include <doctest/doctest.h>

#include "app/match.h"
#include "app/options.h"

#include "rounds.h"

#include <cstddef>
#include <cstdint>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace rounds;

// Criterion A1 P1, the Interface rule "after load" and choice 3: the state after `load` does not
// depend on the config.
TEST_CASE("load: the match starts in Freeze with an empty score and team A on side 0") {
    struct Row {
        const char *name;
        int teamSize;
        bool solo;
        int freezeTicks;
        int roundsToWin;
    };
    const MatchConfig defaults;
    const std::vector<Row> rows = {
        {"the neutral config", 1, false, 0, defaults.roundsToWin},
        {"teamSize 2 and a freeze of 3 ticks", 2, false, kFreeze, defaults.roundsToWin},
        {"solo", 1, true, kFreeze, defaults.roundsToWin},
        {"roundsToWin 1", 1, false, 0, 1},
    };
    const MapData map = spawnCountMap(2, 2);
    for (const Row &row : rows) {
        CAPTURE(row.name);
        MatchConfig config = neutralMatchConfig();
        config.teamSize = row.teamSize;
        config.solo = row.solo;
        config.freezeTicks = row.freezeTicks;
        config.roundsToWin = row.roundsToWin;
        World world;
        loadWorld(world, map, config);

        const WorldState &state = world.state();
        CHECK(state.phase == MatchPhase::Freeze);
        CHECK(state.phaseTimer == 0);
        CHECK(state.roundTimer == 0);
        CHECK(state.roundsWon == Score{0, 0});
        CHECK(state.zoneCounter == Score{0, 0});
        CHECK(state.lastResult == RoundResult::None);
        CHECK(state.sideOfTeamA == 0);
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            CAPTURE(slot);
            if (playerOf(world, slot).active) {
                CHECK(playerOf(world, slot).health == kFullHealth);
            }
        }
    }
}

// Criterion R1 (PLAN 11): a test that starts from the neutral config plays from its first tick and
// ends a round only by the rule that it sets up.
TEST_CASE("load: the neutral config has no freeze and no zone win and no round limit") {
    const MatchConfig neutral = neutralMatchConfig();
    const MatchConfig defaults;
    CHECK(neutral.teamSize == 1);
    CHECK(neutral.freezeTicks == 0);
    CHECK(neutral.zoneWinTicks == 0);
    CHECK(neutral.roundLimitTicks == 0);
    CHECK(neutral.roundsToWin == defaults.roundsToWin);
    CHECK(neutral.bansPerTeam == defaults.bansPerTeam);
    CHECK(neutral.zoneUnlockTicks == defaults.zoneUnlockTicks);
    CHECK(neutral.roundEndTicks == defaults.roundEndTicks);
}

// Criterion R5 (ADR 6.5): `load` resets the match, not only the players.
TEST_CASE("load: a second load after two points and the swap gives the state of a fresh world") {
    const MapData map = spawnCountMap(2, 2);
    MatchConfig config = neutralMatchConfig();
    config.roundsToWin = 3;
    config.roundEndTicks = kRoundEnd;
    World world;
    loadWorld(world, map, config);
    playRound(world, kTeamA);
    playRound(world, kTeamB);
    idle(world, 1); // the first tick of round 3
    REQUIRE(world.state().roundsWon == Score{1, 1});
    REQUIRE(world.state().sideOfTeamA == 1);

    loadWorld(world, map, config);
    World fresh;
    loadWorld(fresh, map, config);
    CHECK(world.hash() == fresh.hash());
}

// Criterion R6 (PLAN 11): `--rounds` reaches the world.
TEST_CASE("load: Match::start copies roundsToWin of the options into the config") {
    const int rounds = 3; // not the default
    const std::uint64_t seed = 341;
    Options options;
    options.roundsToWin = rounds;
    REQUIRE(rounds != MatchConfig{}.roundsToWin);

    Match match;
    const MatchStart start = match.start(options, P341_ASSET_DIR, seed);
    INFO(start.message);
    REQUIRE(start.ok);
    CHECK(match.world().config().roundsToWin == rounds);
}
