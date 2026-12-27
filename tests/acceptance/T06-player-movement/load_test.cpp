#include <doctest/doctest.h>

#include "movement.h"

#include <cstddef>
#include <cstdint>
#include <vector>

using namespace p341;
using namespace movement;

namespace {

// The slots with `active` set.
std::vector<int> activeSlots(const World &world) {
    std::vector<int> slots;
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        if (playerOf(world, slot).active) {
            slots.push_back(slot);
        }
    }
    return slots;
}

} // namespace

// Criterion A6, decisions 113 and 157.
TEST_CASE("load: a side with fewer spawn points than teamSize is an error") {
    struct Row {
        const char *name;
        int side0;
        int side1;
    };
    const std::vector<Row> rows = {
        {"2 on side 0 and 1 on side 1", 2, 1},
        {"1 on side 0 and 2 on side 1", 1, 2},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const MapData map = spawnCountMap(row.side0, row.side1);
        MatchConfig config = neutralMatchConfig();

        config.teamSize = 2;
        World two;
        const LoadResult tooFew = two.load(map, config, 1);
        CHECK_FALSE(tooFew.ok);
        CHECK_FALSE(tooFew.message.empty());

        config.teamSize = 1;
        World one;
        const LoadResult enough = one.load(map, config, 1);
        INFO(enough.message);
        CHECK(enough.ok);
    }
}

// Criterion R1 and decision 157: team A is on side 0, and the spawn index is the place of the slot
// in its team.
TEST_CASE("load: the default config puts all 10 players on their spawn points of arena01") {
    const MapData map = arenaMap();
    const MatchConfig config;
    World world;
    loadWorld(world, map, config);
    CHECK(world.state().tick == 0);

    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        CAPTURE(slot);
        const SpawnPoint *spawnPoint = nullptr;
        int index = 0;
        for (const SpawnPoint &candidate : map.spawns) {
            if (candidate.side != teamOf(slot)) {
                continue;
            }
            if (index == slot % kMaxTeamSize) {
                spawnPoint = &candidate;
                break;
            }
            ++index;
        }
        REQUIRE(spawnPoint != nullptr);

        const PlayerState &state = playerOf(world, slot);
        INFO(text(state), ", spawn point ", vec(spawnPoint->origin));
        CHECK(state.active);
        CHECK(glm::distance(state.origin, spawnPoint->origin) <= kPositionTolerance);
        CHECK(state.yaw == spawnPoint->angle);
        CHECK(state.pitch == 0.0f);
        CHECK(state.velocity == glm::vec3(0.0f));
        CHECK(state.lastButtons == 0);
        CHECK(state.grounded);
    }
}

// Criterion R2 and choice 5 of plan.md: a player is grounded at load, so the first tick emits no
// Land.
TEST_CASE("load: the neutral config has slots 0 and 5 and its first tick moves nobody") {
    const MapData map = flatMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());
    const std::vector<int> expected = {0, 5};
    CHECK(activeSlots(world) == expected);
    CHECK(world.state().tick == 0);

    const glm::vec3 before0 = playerOf(world, 0).origin;
    const glm::vec3 before5 = playerOf(world, 5).origin;
    advance(world, idleCmd());
    // The first tick of a round emits MatchPhase, which names no player.
    for (const GameEvent &event : world.events()) {
        CHECK(event.player == kNone);
    }
    CHECK(world.state().tick == 1);
    INFO("slot 0: ", text(playerOf(world, 0)), ", slot 5: ", text(playerOf(world, 5)));
    CHECK(glm::distance(playerOf(world, 0).origin, before0) <= kPositionTolerance);
    CHECK(glm::distance(playerOf(world, 5).origin, before5) <= kPositionTolerance);
}

// Criterion R3 and decision 125.
TEST_CASE("load: solo needs one spawn point on side 0 only and ignores teamSize") {
    const MapData map = spawnCountMap(1, 0);

    MatchConfig solo = neutralMatchConfig();
    solo.solo = true;
    solo.teamSize = 5;
    World world;
    const LoadResult alone = world.load(map, solo, 1);
    INFO(alone.message);
    REQUIRE(alone.ok);
    const std::vector<int> expected = {0};
    CHECK(activeSlots(world) == expected);

    MatchConfig teams = neutralMatchConfig();
    teams.solo = false;
    teams.teamSize = 1;
    World other;
    const LoadResult noSide1 = other.load(map, teams, 1);
    CHECK_FALSE(noSide1.ok);
    CHECK_FALSE(noSide1.message.empty());
}

// Criterion R4 and choice 2 of plan.md.
TEST_CASE("load: a teamSize of 0 or 6 is an error and solo ignores it") {
    const MapData map = arenaMap();
    for (const int teamSize : {0, kMaxTeamSize + 1}) {
        CAPTURE(teamSize);
        MatchConfig config = neutralMatchConfig();
        config.teamSize = teamSize;
        World teams;
        const LoadResult outOfRange = teams.load(map, config, 1);
        CHECK_FALSE(outOfRange.ok);
        CHECK_FALSE(outOfRange.message.empty());

        config.solo = true;
        World solo;
        const LoadResult alone = solo.load(map, config, 1);
        INFO(alone.message);
        CHECK(alone.ok);
    }
}

// Criterion R5: `load` resets everything and seeds the generator.
TEST_CASE("load: a second load gives the state of a fresh world and the seed changes the hash") {
    const MapData map = flatMap();
    const MatchConfig config = neutralMatchConfig();
    const std::uint64_t seed = 1;

    World fresh;
    loadWorld(fresh, map, config, seed);

    World world;
    loadWorld(world, map, config, seed);
    for (int tick = 1; tick <= 200; ++tick) {
        // The last tick jumps, so the event list is not empty before the second load.
        advance(world, forwardCmd(30.0f, tick == 200 ? kButtonJump : std::uint16_t{0}));
    }
    REQUIRE(world.hash() != fresh.hash());
    REQUIRE_FALSE(world.events().empty());

    loadWorld(world, map, config, seed);
    CHECK(world.hash() == fresh.hash());
    CHECK(world.events().empty());

    World otherSeed;
    loadWorld(otherSeed, map, config, 2);
    CHECK(otherSeed.hash() != fresh.hash());
}
