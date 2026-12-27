#include <doctest/doctest.h>

#include "app/loop.h"
#include "app/match.h"
#include "app/options.h"
#include "map/map.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "scene.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

using namespace p341;

namespace {

const std::uint64_t kSeed = 341;
const float kFastSpeed = 400.0f; // a maxSpeed that is not the default
const float kSteadyTolerance = 1.0f;
// Enough ticks to reach the steady speed, and too few to cross a fixture room or the spawn room.
const int kSteadyTicks = 50;

Options optionsOf(std::string map, int teamSize, bool solo) {
    Options options;
    options.map = std::move(map);
    options.teamSize = teamSize;
    options.solo = solo;
    return options;
}

MoveTuning fastTuning() {
    MoveTuning tuning;
    tuning.maxSpeed = kFastSpeed;
    return tuning;
}

// The hash of a default match after `ticks` ticks with slot 0 going forward.
std::uint64_t hashAfterTicks(std::uint64_t seed, int ticks) {
    Match match;
    REQUIRE(match.start(Options{}, P341_ASSET_DIR, seed).ok);
    const UserCmd forward = scene::forwardCmd(match.world().state().players[0].yaw);
    for (int i = 0; i < ticks; ++i) {
        match.tick(forward);
    }
    return match.world().hash();
}

} // namespace

// Criterion R8 (ADR 7, step 4).
TEST_CASE("clock: alpha is the part of a tick that is left after advance") {
    const TickClock fresh(0);
    CHECK(fresh.alpha() == 0.0f);

    TickClock clock(0);
    CHECK(clock.advance(kTickNanoseconds * 3 / 2) == 1); // 12 ms
    CHECK_NEAR(clock.alpha(), 0.5f);
    CHECK(clock.advance(kTickNanoseconds * 2) == 1); // 16 ms
    CHECK_NEAR(clock.alpha(), 0.0f);

    // A stall of one second: the time above kMaxTicksPerFrame ticks is dropped.
    TickClock stalled(0);
    CHECK(stalled.advance(kNanosecondsPerSecond) == kMaxTicksPerFrame);
    CHECK_NEAR(stalled.alpha(), 0.0f);
}

// Criterion R9 (decisions 157, 208), and the worry "a tuning value does not reach the simulation".
TEST_CASE("tuning: setMoveTuning changes the speed of the next ticks and keeps the hash") {
    const MapData map = movement::flatMap();
    World world;
    scene::loadWorld(world, map, neutralMatchConfig());
    const MatchConfig loaded = world.config();
    const UserCmd forward = scene::forwardCmd(0.0f);
    const auto steadySpeed = [&] {
        for (int i = 0; i < kSteadyTicks; ++i) {
            scene::tick(world, forward);
        }
        return scene::horizontal(world.state().players[0].velocity);
    };

    std::uint64_t before = world.hash();
    world.setMoveTuning(fastTuning());
    CHECK(world.hash() == before);
    CHECK(world.config().move.maxSpeed == kFastSpeed);
    CHECK(world.config().teamSize == loaded.teamSize);
    CHECK(world.config().solo == loaded.solo);
    const float fast = steadySpeed();
    CAPTURE(fast);
    CHECK(scene::isNear(fast, kFastSpeed, kSteadyTolerance));

    before = world.hash();
    world.setMoveTuning(MoveTuning{});
    CHECK(world.hash() == before);
    CHECK(world.config().move.maxSpeed == MoveTuning{}.maxSpeed);
    const float normal = steadySpeed();
    CAPTURE(normal);
    CHECK(scene::isNear(normal, MoveTuning{}.maxSpeed, kSteadyTolerance));
}

// Criterion R10, the starts (ADR 11, PLAN 11), and the worry "the app runs the world with the wrong
// map or players".
TEST_CASE("match: start loads the map and the players of the options or returns the error") {
    struct Row {
        const char *name;
        Options options;
        bool ok;
        std::vector<int> active;
        std::string messagePart; // of a start that is not ok
    };
    const std::vector<Row> rows = {
        {"default", Options{}, true, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9}, ""},
        {"boost01 with 2 per team", optionsOf("boost01", 2, false), true, {0, 1, 5, 6}, ""},
        {"solo", optionsOf(Options{}.map, kDefaultTeamSize, true), true, {0}, ""},
        {"no such map", optionsOf("nosuchmap", kDefaultTeamSize, false), false, {}, "nosuchmap"},
        {"boost01 with 5 per team", optionsOf("boost01", 5, false), false, {}, ""},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        Match match;
        const MatchStart start = match.start(row.options, P341_ASSET_DIR, kSeed);
        CAPTURE(start.message);
        REQUIRE(start.ok == row.ok);
        if (!row.ok) {
            CHECK_FALSE(start.message.empty());
            CHECK(start.message.find(row.messagePart) != std::string::npos);
            continue;
        }
        CHECK(start.message.empty());
        CHECK(scene::activeSlots(match.world().state()) == row.active);
        CHECK(scene::sameBytes(match.previous(), match.world().state()));

        // The same map, players and seed, loaded by hand, give the same state.
        const MapData map =
            movement::loaded(std::string(P341_ASSET_DIR) + "/maps/" + row.options.map + ".map");
        MatchConfig config = neutralMatchConfig();
        config.teamSize = row.options.teamSize;
        config.solo = row.options.solo;
        World reference;
        scene::loadWorld(reference, map, config, kSeed);
        CHECK(match.world().hash() == reference.hash());
    }
}

// Criterion R10, the ticks (ADR 7 step 3), and the worry "the app runs the world with the wrong
// commands".
TEST_CASE("match: tick keeps the state before it and sends the command to slot 0 only") {
    Match match;
    REQUIRE(match.start(Options{}, P341_ASSET_DIR, kSeed).ok);
    const WorldState before = match.world().state();
    const UserCmd forward = scene::forwardCmd(before.players[0].yaw);

    match.tick(forward);
    CHECK(scene::sameBytes(match.previous(), before));
    CHECK(match.world().state().tick == 1U);

    // A freeze ignores movement, so 50 more ticks follow it.
    const int ticks = match.world().config().freezeTicks + 50;
    for (int i = 1; i < ticks; ++i) {
        match.tick(forward);
    }
    const WorldState &after = match.world().state();
    CHECK(after.tick == static_cast<std::uint64_t>(ticks));
    CHECK(match.previous().tick == static_cast<std::uint64_t>(ticks - 1));
    CHECK(scene::horizontal(after.players[0].origin - before.players[0].origin) > 50.0f);
    for (int slot = 1; slot < kMaxPlayers; ++slot) {
        CAPTURE(slot);
        CHECK(scene::playerOf(after, slot).origin.x == scene::playerOf(before, slot).origin.x);
        CHECK(scene::playerOf(after, slot).origin.y == scene::playerOf(before, slot).origin.y);
    }

    // Equal seed and commands give equal states. The seed reaches the world.
    CHECK(hashAfterTicks(kSeed, ticks) == match.world().hash());
    CHECK(hashAfterTicks(kSeed + 1, ticks) != match.world().hash());
}

// The worry "a tuning value does not reach the simulation": the panel calls Match, not World.
TEST_CASE("match: setMoveTuning reaches the world") {
    Match match;
    REQUIRE(match.start(Options{}, P341_ASSET_DIR, kSeed).ok);
    const UserCmd forward = scene::forwardCmd(match.world().state().players[0].yaw);

    match.setMoveTuning(fastTuning());
    CHECK(match.world().config().move.maxSpeed == kFastSpeed);
    // A freeze ignores movement, so the run starts after it.
    for (int i = 0; i < match.world().config().freezeTicks; ++i) {
        match.tick(UserCmd{});
    }
    for (int i = 0; i < kSteadyTicks; ++i) {
        match.tick(forward);
    }
    const float fast = scene::horizontal(match.world().state().players[0].velocity);
    CAPTURE(fast);
    CHECK(scene::isNear(fast, kFastSpeed, kSteadyTolerance));
}
