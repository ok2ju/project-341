#include <doctest/doctest.h>

#include "rounds.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <string>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace rounds;

// Criterion A4, decisions 129 and 208 and the worry "a MatchPhase event is missing or doubled".
// Every tick of a match of three rounds is checked: `phaseEvents` is "" for a tick with no
// MatchPhase event.
TEST_CASE("event: a phase change and the first tick of a round emit exactly one MatchPhase") {
    struct Row {
        const char *name;
        int freezeTicks;
        const char *firstPhase;
    };
    const std::vector<Row> rows = {
        {"a freeze of 3 ticks", kFreeze, "Freeze"},
        {"no freeze", 0, "Playing"},
    };
    // With roundsToWin 2 the third round ends the match.
    const std::array<int, 3> winners = {kTeamA, kTeamB, kTeamA};
    const MapData map = spawnCountMap(2, 2);
    for (const Row &row : rows) {
        CAPTURE(row.name);
        MatchConfig config = neutralMatchConfig();
        config.freezeTicks = row.freezeTicks;
        config.roundsToWin = 2;
        config.roundEndTicks = kRoundEnd;
        World world;
        loadWorld(world, map, config);

        for (std::size_t round = 0; round < winners.size(); ++round) {
            CAPTURE(round);
            idle(world, 1); // the first tick of the round
            CHECK(phaseEvents(world) == row.firstPhase);
            if (row.freezeTicks > 0) {
                for (int tick = 2; tick <= row.freezeTicks; ++tick) {
                    CAPTURE(tick);
                    idle(world, 1);
                    CHECK(phaseEvents(world) == "");
                }
                idle(world, 1); // the first Playing tick
                CHECK(phaseEvents(world) == "Playing");
            }

            winRound(world, winners[round]); // the result tick
            CHECK(phaseEvents(world) == "RoundEnd");
            for (int tick = 1; tick <= kRoundEnd; ++tick) {
                CAPTURE(tick);
                idle(world, 1);
                CHECK(phaseEvents(world) == "");
            }
        }

        idle(world, 1); // the first MatchEnd tick
        CHECK(phaseEvents(world) == "MatchEnd");
        idle(world, 1);
        CHECK(phaseEvents(world) == "");
    }
}

// Criterion A6, choice 6 and the worry "solo leaves Playing".
TEST_CASE("event: with solo the world plays from the first tick and never decides a result") {
    const int ticks = 50;
    const MapData map = flatMap();
    MatchConfig config = neutralMatchConfig();
    config.solo = true;
    config.freezeTicks = kFreeze;
    config.roundLimitTicks = 5;
    World world;
    loadWorld(world, map, config);

    // The freeze is ignored: slot 0 moves on tick 1.
    const glm::vec3 start = playerOf(world, kMover).origin;
    advance(world, kMover, forwardCmd());
    CHECK(phaseEvents(world) == "Playing");
    INFO(text(playerOf(world, kMover)));
    CHECK(playerOf(world, kMover).origin != start);

    BrokenTicks notPlaying;
    notPlaying.add(1, world.state().phase != MatchPhase::Playing);
    for (int tick = 2; tick <= ticks; ++tick) {
        advance(world, kMover, forwardCmd());
        notPlaying.add(tick, world.state().phase != MatchPhase::Playing);
    }
    // Past the round limit, and now with no living player.
    kill(world, kMover);
    for (int tick = ticks + 1; tick <= 2 * ticks; ++tick) {
        idle(world, 1);
        notPlaying.add(tick, world.state().phase != MatchPhase::Playing);
    }
    CAPTURE(notPlaying.firstTick);
    CHECK(notPlaying.count == 0);
    CHECK(world.state().roundsWon == Score{0, 0});
    CHECK(world.state().lastResult == RoundResult::None);
}
