#include <doctest/doctest.h>

#include "rounds.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace rounds;

// Criterion A1 P4, decision 129 and the worry "a phase lasts one tick too long or too short".
TEST_CASE("phase: Freeze covers exactly freezeTicks ticks") {
    struct Row {
        const char *name;
        int freezeTicks;
    };
    const std::vector<Row> rows = {
        {"3 ticks", 3},
        {"1 tick", 1},
        {"0 ticks: the first tick is a Playing tick", 0},
    };
    const MapData map = spawnCountMap(2, 2);
    for (const Row &row : rows) {
        CAPTURE(row.name);
        MatchConfig config = neutralMatchConfig();
        config.freezeTicks = row.freezeTicks;
        World world;
        loadWorld(world, map, config);

        for (int tick = 1; tick <= row.freezeTicks; ++tick) {
            CAPTURE(tick);
            idle(world, 1);
            CHECK(world.state().phase == MatchPhase::Freeze);
        }
        idle(world, 1);
        CHECK(world.state().phase == MatchPhase::Playing);
    }
}

// Criterion A1 P5 and the Interface rule "in Freeze a tick stores yaw and pitch and changes no
// other player field".
TEST_CASE("phase: a player in Freeze turns its view and does not move or crouch or jump") {
    const float yaw = 90.0f;
    const float pitch = 10.0f;
    const int playingTicks = 50;
    const MapData map = spawnCountMap(2, 2);
    MatchConfig config = neutralMatchConfig();
    config.freezeTicks = kFreeze;
    World world;
    loadWorld(world, map, config);
    UserCmd held = forwardCmd(yaw, kButtonJump | kButtonCrouch);
    held.pitch = pitch;

    for (int tick = 1; tick <= kFreeze; ++tick) {
        CAPTURE(tick);
        const WorldState before = world.state();
        advance(world, kMover, held);
        REQUIRE(world.state().phase == MatchPhase::Freeze);

        const PlayerState &mover = playerOf(world, kMover);
        INFO(text(mover));
        CHECK(hasSameMotion(mover, before.players[kMover]));
        CHECK_FALSE(mover.crouched);
        CHECK(mover.yaw == yaw);
        CHECK(mover.pitch == pitch);
        CHECK(eventCount(world, EventType::Jump, kMover) == 0);

        // No other field changes. Slot 5 gets the empty command, so its angles are 0.
        PlayerState expectedMover = before.players[kMover];
        expectedMover.yaw = yaw;
        expectedMover.pitch = pitch;
        CHECK(sameBytes(mover, expectedMover));
        PlayerState expectedEnemy = before.players[kEnemy];
        expectedEnemy.yaw = 0.0f;
        expectedEnemy.pitch = 0.0f;
        CHECK(sameBytes(playerOf(world, kEnemy), expectedEnemy));
    }

    const glm::vec3 start = playerOf(world, kMover).origin;
    for (int tick = 0; tick < playingTicks; ++tick) {
        advance(world, kMover, held);
    }
    INFO(text(playerOf(world, kMover)));
    CHECK(playerOf(world, kMover).origin != start);
}

// Criterion A1 P6 and decision 129: the round timer counts the Playing ticks of the round.
TEST_CASE("phase: roundTimer is 1 on the first Playing tick and does not grow in RoundEnd") {
    const MapData map = spawnCountMap(2, 2);
    MatchConfig config = neutralMatchConfig();
    config.freezeTicks = kFreeze;
    config.roundEndTicks = kRoundEnd;
    World world;
    loadWorld(world, map, config);

    for (int tick = 1; tick <= kFreeze; ++tick) {
        CAPTURE(tick);
        idle(world, 1);
        CHECK(world.state().roundTimer == 0);
    }
    idle(world, 1);
    CHECK(world.state().roundTimer == 1);
    idle(world, 1);
    CHECK(world.state().roundTimer == 2);

    winRound(world, kTeamA); // the third Playing tick
    REQUIRE(world.state().phase == MatchPhase::RoundEnd);
    CHECK(world.state().roundTimer == 3);
    for (int tick = 1; tick <= kRoundEnd; ++tick) {
        CAPTURE(tick);
        idle(world, 1);
        CHECK(world.state().roundTimer == 3);
    }
}

// Criterion A1 P10, decision 129 and the worry "a phase lasts one tick too long or too short". The
// freeze of round 2 shows that the round starts on tick T + E + 1 and not one tick later.
TEST_CASE("phase: RoundEnd covers the result tick and exactly roundEndTicks more ticks") {
    const int freezeTicks = 2;
    const MapData map = spawnCountMap(2, 2);
    MatchConfig config = neutralMatchConfig();
    config.freezeTicks = freezeTicks;
    config.roundEndTicks = kRoundEnd;
    World world;
    loadWorld(world, map, config);
    enterPlaying(world);

    winRound(world, kTeamA); // tick T
    CHECK(world.state().phase == MatchPhase::RoundEnd);
    CHECK(world.state().phaseTimer == 0);

    // Ticks T + 1 to T + E: the players move.
    for (int tick = 1; tick <= kRoundEnd; ++tick) {
        CAPTURE(tick);
        const glm::vec3 before = playerOf(world, kMover).origin;
        advance(world, kMover, forwardCmd());
        CHECK(world.state().phase == MatchPhase::RoundEnd);
        INFO(text(playerOf(world, kMover)));
        CHECK(playerOf(world, kMover).origin != before);
    }

    // Tick T + E + 1 is the first tick of round 2.
    advance(world, kMover, forwardCmd());
    CHECK(world.state().phase == MatchPhase::Freeze);
    CHECK(world.state().roundTimer == 0);
    CHECK(phaseEvents(world) == "Freeze");
    INFO(text(playerOf(world, kMover)));
    CHECK(playerOf(world, kMover).origin == spawnOrigin(map, kMover, 0));

    idle(world, freezeTicks - 1);
    CHECK(world.state().phase == MatchPhase::Freeze);
    idle(world, 1);
    CHECK(world.state().phase == MatchPhase::Playing);
    CHECK(world.state().roundTimer == 1);
}

// Criterion A1 P11, the Interface rule "in MatchEnd a tick changes tick and phaseTimer only" and
// the worry "the match goes on after a team has won".
TEST_CASE("phase: the match ends when a team has roundsToWin points and MatchEnd changes nothing") {
    const int matchEndTicks = 50;
    const MapData map = spawnCountMap(2, 2);
    MatchConfig config = neutralMatchConfig();
    config.roundsToWin = 2;
    config.roundEndTicks = kRoundEnd;
    World world;
    loadWorld(world, map, config);

    // One point is not enough: round 2 starts.
    playRound(world, kTeamA);
    idle(world, 1);
    CHECK(world.state().phase == MatchPhase::Playing);
    CHECK(world.state().roundsWon == Score{1, 0});

    winRound(world, kTeamA);
    CHECK(world.state().phase == MatchPhase::RoundEnd);
    for (int tick = 1; tick <= kRoundEnd; ++tick) {
        CAPTURE(tick);
        idle(world, 1);
        CHECK(world.state().phase == MatchPhase::RoundEnd);
    }
    idle(world, 1);
    CHECK(world.state().phase == MatchPhase::MatchEnd);
    CHECK(world.state().roundsWon == Score{2, 0});
    CHECK_FALSE(playerOf(world, kEnemy).alive); // no round 3 started

    const WorldState before = world.state();
    BrokenTicks withEvents;
    for (int tick = 1; tick <= matchEndTicks; ++tick) {
        advanceAll(world, forwardCmd(0.0f, kButtonJump));
        withEvents.add(tick, !world.events().empty());
    }
    CAPTURE(withEvents.firstTick);
    CHECK(withEvents.count == 0);

    WorldState after = world.state();
    CHECK(after.tick == before.tick + static_cast<std::uint64_t>(matchEndTicks));
    CHECK(after.phase == MatchPhase::MatchEnd);
    CHECK(after.roundsWon == before.roundsWon);
    CHECK(sameBytes(after.players, before.players));
    // Nothing else changes either.
    after.tick = before.tick;
    after.phaseTimer = before.phaseTimer;
    CHECK(sameBytes(after, before));
}
