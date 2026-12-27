#include <doctest/doctest.h>

#include "rounds.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace rounds;

// Criterion A1 P2, choice 5 and the worry "the swap happens twice or never".
TEST_CASE("round start: the sides swap once after the point that makes the score sum "
          "roundsToWin - 1") {
    struct Row {
        const char *name;
        int winner;
        Score roundsWon;
        int sideOfTeamA;
    };
    const std::vector<Row> rows = {
        {"round 2, after the first point", kTeamA, {1, 0}, 0},
        {"round 3, after the second point", kTeamB, {1, 1}, 1},
        {"round 4, after the third point", kTeamA, {2, 1}, 1},
    };
    const MapData map = spawnCountMap(2, 2);
    MatchConfig config = neutralMatchConfig();
    config.roundsToWin = 3;
    config.roundEndTicks = kRoundEnd;
    World world;
    loadWorld(world, map, config);
    CHECK(world.state().sideOfTeamA == 0);

    for (const Row &row : rows) {
        CAPTURE(row.name);
        playRound(world, row.winner);
        idle(world, 1); // the first tick of the next round
        REQUIRE(world.state().phase == MatchPhase::Playing);
        CHECK(world.state().roundsWon == row.roundsWon);
        CHECK(world.state().sideOfTeamA == row.sideOfTeamA);
    }
}

// Criterion A1 P3 and decision 157. The freeze keeps each player on its spawn point for the first
// tick of the round, so the origins are exact.
TEST_CASE("round start: each active player stands on the spawn point of its team's side") {
    struct Row {
        const char *name;
        int roundsToWin;
        int sideOfTeamA;
    };
    const std::vector<Row> rows = {
        {"before the swap", 3, 0},
        {"after the swap", 2, 1},
    };
    const std::array<int, 4> active = {0, 1, 5, 6};
    const glm::vec3 away(0.0f, -256.0f, 0.0f);
    const MapData map = spawnCountMap(2, 2);
    for (const Row &row : rows) {
        CAPTURE(row.name);
        MatchConfig config = neutralMatchConfig();
        config.teamSize = 2;
        config.freezeTicks = kFreeze;
        config.roundsToWin = row.roundsToWin;
        config.roundEndTicks = kRoundEnd;
        World world;
        loadWorld(world, map, config);
        enterPlaying(world);

        // Every player is away from its spawn point, also the players that die now.
        WorldState state = world.state();
        for (const int slot : active) {
            state.players[static_cast<std::size_t>(slot)].origin += away;
        }
        world.restoreState(state);
        winRound(world, kTeamA);

        // The living players walk in RoundEnd.
        const glm::vec3 resultOrigin = playerOf(world, kMover).origin;
        for (int tick = 0; tick < kRoundEnd; ++tick) {
            advanceAll(world, forwardCmd(90.0f));
        }
        REQUIRE(world.state().phase == MatchPhase::RoundEnd);
        CHECK(playerOf(world, kMover).origin != resultOrigin);

        idle(world, 1); // the first tick of round 2
        REQUIRE(world.state().phase == MatchPhase::Freeze);
        CHECK(world.state().sideOfTeamA == row.sideOfTeamA);
        for (const int slot : active) {
            CAPTURE(slot);
            INFO(text(playerOf(world, slot)));
            CHECK(playerOf(world, slot).origin == spawnOrigin(map, slot, row.sideOfTeamA));
        }
    }
}

// Criterion A1 P12 and decision 214.
TEST_CASE("round start: a dead player stays dead in RoundEnd and lives again in the next round") {
    const std::array<int, 3> dead = {1, 5, 6};
    const std::array<int, 4> active = {0, 1, 5, 6};
    const MapData map = spawnCountMap(2, 2);
    MatchConfig config = neutralMatchConfig();
    config.teamSize = 2;
    config.roundEndTicks = kRoundEnd;
    World world;
    loadWorld(world, map, config);
    enterPlaying(world);
    for (const int slot : dead) {
        kill(world, slot);
    }

    // The result tick and the ticks of RoundEnd.
    for (int tick = 0; tick <= kRoundEnd; ++tick) {
        CAPTURE(tick);
        idle(world, 1);
        REQUIRE(world.state().phase == MatchPhase::RoundEnd);
        CHECK(playerOf(world, kMover).alive);
        for (const int slot : dead) {
            CAPTURE(slot);
            CHECK_FALSE(playerOf(world, slot).alive);
        }
    }

    idle(world, 1); // the first tick of round 2
    for (const int slot : active) {
        CAPTURE(slot);
        CHECK(playerOf(world, slot).alive);
    }
}

// Criterion A3, decisions 157 and 214, PLAN 11 "resets it at round start" and the worry "a field
// keeps its value over a round start".
TEST_CASE("round start: the round fields and the player fields are reset and the score is kept") {
    const float yaw = 30.0f;
    const float pitch = 5.0f;
    const int deadSlot = 6;
    const MapData map = spawnCountMap(2, 2);
    MatchConfig config = neutralMatchConfig();
    config.teamSize = 2;
    config.freezeTicks = kFreeze;
    config.roundEndTicks = kRoundEnd;
    World world;
    loadWorld(world, map, config);

    // The last RoundEnd tick of a round that team A won. Every field that a round start resets is
    // away from its start value. The inactive slots get the same values and stay inactive.
    WorldState dirty = world.state();
    dirty.phase = MatchPhase::RoundEnd;
    dirty.phaseTimer = config.roundEndTicks;
    dirty.roundTimer = 9;
    dirty.roundsWon = {1, 0};
    dirty.zoneCounter = {4, 5};
    dirty.lastResult = RoundResult::TeamA;
    for (PlayerState &player : dirty.players) {
        player.origin += glm::vec3(40.0f, -200.0f, 50.0f);
        player.velocity = glm::vec3(10.0f, 20.0f, 30.0f);
        player.footstepDistance = 50.0f;
        player.lastButtons = kButtonJump | kButtonCrouch;
        player.grounded = false;
        player.crouched = true;
        player.onJumpPad = true;
        player.health = 1;
    }
    dirty.players[static_cast<std::size_t>(deadSlot)].alive = false;
    world.restoreState(dirty);

    UserCmd held = forwardCmd(yaw, kButtonJump);
    held.pitch = pitch;
    advanceAll(world, held);

    const WorldState &state = world.state();
    CHECK(state.tick == dirty.tick + 1U);
    CHECK(state.phase == MatchPhase::Freeze);
    CHECK(state.roundTimer == 0);
    CHECK(state.zoneCounter == Score{0, 0});
    CHECK(state.roundsWon == Score{1, 0});
    CHECK(state.lastResult == RoundResult::TeamA);
    CHECK(state.sideOfTeamA == 0);
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        CAPTURE(slot);
        const PlayerState &player = playerOf(world, slot);
        if (!isActiveSlot(config, slot)) {
            CHECK(sameBytes(player, dirty.players[static_cast<std::size_t>(slot)]));
            continue;
        }
        INFO(text(player));
        CHECK(player.active);
        CHECK(player.origin == spawnOrigin(map, slot, 0));
        CHECK(player.velocity == glm::vec3(0.0f));
        CHECK(player.yaw == yaw);
        CHECK(player.pitch == pitch);
        CHECK(player.footstepDistance == 0.0f);
        CHECK(player.lastButtons == 0);
        CHECK(player.grounded);
        CHECK_FALSE(player.crouched);
        CHECK_FALSE(player.onJumpPad);
        CHECK(player.alive);
        CHECK(player.health == kFullHealth);
    }
}
