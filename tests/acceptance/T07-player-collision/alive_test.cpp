#include <doctest/doctest.h>

#include "players.h"

#include <cstring>

using namespace p341;
using namespace movement;
using namespace players;

// Criterion R3 and decision 208: `load` sets `alive` for each active player.
TEST_CASE("alive: after load the active slots are alive and the inactive slots are not") {
    SUBCASE("arena01 with the default config: all 10 slots") {
        const MapData map = arenaMap();
        const MatchConfig config;
        World world;
        loadWorld(world, map, config);
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            CAPTURE(slot);
            CHECK(playerOf(world, slot).alive);
        }
    }
    SUBCASE("the flat room with the neutral config: slots 0 and 5") {
        const MapData map = flatMap();
        World world;
        loadWorld(world, map, neutralMatchConfig());
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            CAPTURE(slot);
            CHECK(playerOf(world, slot).alive == (slot == kMover || slot == kEnemy));
        }
    }
}

// Criterion A1 P10 and the worry "a dead player still blocks": dead players block nothing
// (PLAN 7), and `tick` skips a dead player (choice 2 of plan.md). `B` is slot 5 on its spawn point
// of the flat room, with `alive` false.
TEST_CASE("alive: a dead player blocks nothing and tick leaves it alone") {
    const MapData map = flatMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());
    REQUIRE(playerOf(world, kEnemy).alive);
    kill(world, kEnemy);
    const PlayerState dead = playerOf(world, kEnemy);

    SUBCASE("a player walks through it") {
        placeOnGround(world, kMover, dead.origin - glm::vec3(100.0f, 0.0f, 0.0f));
        for (int tick = 1; tick <= 250; ++tick) {
            advance(world, kMover, forwardCmd());
        }
        INFO("M: ", text(playerOf(world, kMover)));
        CHECK(playerOf(world, kMover).origin.x > dead.origin.x + 30.0f);
    }
    SUBCASE("a player falls through it to the floor") {
        placeInAir(world, kMover, headOf(dead) + glm::vec3(0.0f, 0.0f, 50.0f));
        for (int tick = 1; tick <= 125; ++tick) {
            advance(world);
        }
        INFO("M: ", text(playerOf(world, kMover)));
        CHECK(isOnFloor(playerOf(world, kMover), 0.0f));
    }
    SUBCASE("tick changes no byte of it and emits no event for it") {
        BrokenTicks changes;
        BrokenTicks events;
        for (int tick = 1; tick <= 100; ++tick) {
            advance(world, kEnemy, forwardCmd(0.0f, kButtonJump));
            changes.add(tick,
                        std::memcmp(&playerOf(world, kEnemy), &dead, sizeof(PlayerState)) != 0);
            bool isNamed = false;
            for (const GameEvent &event : world.events()) {
                isNamed = isNamed || event.player == kEnemy || event.other == kEnemy;
            }
            events.add(tick, isNamed);
        }
        INFO("B: ", text(playerOf(world, kEnemy)));
        CHECK(world.state().tick == 100); // the world did tick
        CAPTURE(changes.firstTick);
        CHECK(changes.count == 0);
        CAPTURE(events.firstTick);
        CHECK(events.count == 0);
    }
}
