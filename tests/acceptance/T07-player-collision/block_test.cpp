#include <doctest/doctest.h>

#include "players.h"

#include <vector>

using namespace p341;
using namespace movement;
using namespace players;

// The rules of PLAN 7 "Player collision" for players that meet on the floor. `M` is slot 0. `B`
// stands at rest with empty commands. Every map is the flat room.

// Criterion A1 P1 and the first half of P2, and the worries "two players end inside each other"
// and "a player is pushed": a living player blocks an enemy and a teammate, and it stays where it
// is.
TEST_CASE("block: a player that runs into an enemy or a teammate stops at its box") {
    struct Row {
        const char *name;
        int teamSize;
        int other;
    };
    const std::vector<Row> rows = {
        {"enemy", 1, kEnemy},
        {"teammate", 2, kTeammate},
    };
    const MapData map = spawnCountMap(2, 2);
    for (const Row &row : rows) {
        CAPTURE(row.name);
        MatchConfig config = neutralMatchConfig();
        config.teamSize = row.teamSize;
        World world;
        loadWorld(world, map, config);
        const PlayerState start = playerOf(world, row.other);
        placeOnGround(world, kMover, start.origin - glm::vec3(100.0f, 0.0f, 0.0f));

        BrokenTicks overlaps;
        BrokenTicks pushes;
        for (int tick = 1; tick <= 250; ++tick) {
            advance(world, kMover, forwardCmd());
            overlaps.add(tick, overlapCount(world) > 0);
            pushes.add(tick, !hasSameMotion(playerOf(world, row.other), start));
        }
        INFO("M: ", text(playerOf(world, kMover)));
        INFO("B: ", text(playerOf(world, row.other)));
        CHECK(touchesAlongX(playerOf(world, kMover), playerOf(world, row.other)));
        CHECK(std::abs(playerOf(world, kMover).velocity.x) <= 1.0f);
        CAPTURE(overlaps.firstTick);
        CHECK(overlaps.count == 0);
        CAPTURE(pushes.firstTick);
        CHECK(pushes.count == 0);
    }
}

// Criterion A1 P2, second half: two players that run into each other stop face to face.
TEST_CASE("block: two players that run head-on into each other stop face to face") {
    const MapData map = flatMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());
    placeOnGround(world, kMover, {-100.0f, 0.0f, 24.0f});
    placeOnGround(world, kEnemy, {100.0f, 0.0f, 24.0f});

    Commands cmds{};
    cmds[kMover] = forwardCmd(0.0f);
    cmds[kEnemy] = forwardCmd(180.0f);
    BrokenTicks overlaps;
    for (int tick = 1; tick <= 250; ++tick) {
        world.tick(cmds);
        overlaps.add(tick, overlapCount(world) > 0);
    }
    INFO("slot 0: ", text(playerOf(world, kMover)));
    INFO("slot 5: ", text(playerOf(world, kEnemy)));
    CHECK(touchesAlongX(playerOf(world, kMover), playerOf(world, kEnemy)));
    CAPTURE(overlaps.firstTick);
    CHECK(overlaps.count == 0);
}

// Criterion A1 P3 and the worry "a player sticks to another player": a player that meets a box at
// an angle slides along its side and passes it.
TEST_CASE("block: a player that meets another player at 45 degrees slides along it and passes") {
    const MapData map = flatMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());
    const PlayerState start = playerOf(world, kEnemy);
    // M meets the west face of B after 30 units and has 10 more units of that face to slide along.
    placeOnGround(world, kMover, start.origin + glm::vec3(-60.0f, -10.0f, 0.0f));

    const float passedX = start.origin.x + 30.0f;
    BrokenTicks overlaps;
    BrokenTicks pushes;
    BrokenTicks stalls; // ticks before the pass on which M.origin.y does not grow
    bool hasTouched = false;
    int passTick = 0;
    for (int tick = 1; tick <= 250 && passTick == 0; ++tick) {
        const float lastY = playerOf(world, kMover).origin.y;
        advance(world, kMover, forwardCmd(45.0f));
        const PlayerState &mover = playerOf(world, kMover);
        overlaps.add(tick, overlapCount(world) > 0);
        pushes.add(tick, !hasSameMotion(playerOf(world, kEnemy), start));
        stalls.add(tick, mover.origin.y <= lastY);
        hasTouched = hasTouched || touchesAlongX(mover, playerOf(world, kEnemy));
        if (mover.origin.x > passedX) {
            passTick = tick;
        }
    }
    INFO("M: ", text(playerOf(world, kMover)));
    CHECK(passTick > 0);
    CHECK(hasTouched); // M did meet the west face on its way
    CAPTURE(stalls.firstTick);
    CHECK(stalls.count == 0);
    CAPTURE(overlaps.firstTick);
    CHECK(overlaps.count == 0);
    CAPTURE(pushes.firstTick);
    CHECK(pushes.count == 0);
}

// Criterion A1 P6 and ADR 8: players move in slot order, each against the current positions of the
// others. Two players run along +X in one line, 1 unit apart. With the lower slot in front, the
// front player has moved on when the rear player moves. With the lower slot behind, the rear player
// moves first and meets the front player where it still stands.
TEST_CASE("block: players move in slot order against the current positions of the others") {
    const MapData map = flatMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());
    const glm::vec3 front(0.0f, 0.0f, 24.0f);
    const glm::vec3 rear = front - glm::vec3(kPlayerMaxs.x - kPlayerMins.x + 1.0f, 0.0f, 0.0f);
    Commands cmds{};
    cmds[kMover] = forwardCmd();
    cmds[kEnemy] = forwardCmd();

    SUBCASE("slot 0 in front: the gap stays 1 unit") {
        placeOnGround(world, kMover, front);
        placeOnGround(world, kEnemy, rear);
        BrokenTicks overlaps;
        BrokenTicks gapChanges;
        for (int tick = 1; tick <= 50; ++tick) {
            world.tick(cmds);
            overlaps.add(tick, overlapCount(world) > 0);
            const float gap = gapX(playerOf(world, kEnemy), playerOf(world, kMover));
            gapChanges.add(tick, !isNear(gap, 1.0f, 0.05f));
        }
        CAPTURE(gapChanges.firstTick);
        CHECK(gapChanges.count == 0);
        CAPTURE(overlaps.firstTick);
        CHECK(overlaps.count == 0);
        CHECK(playerOf(world, kMover).origin.x > front.x + 50.0f); // both did run
    }
    SUBCASE("slot 5 in front: slot 0 is stopped once and falls behind") {
        placeOnGround(world, kMover, rear);
        placeOnGround(world, kEnemy, front);
        BrokenTicks overlaps;
        for (int tick = 1; tick <= 50; ++tick) {
            world.tick(cmds);
            overlaps.add(tick, overlapCount(world) > 0);
        }
        const float gap = gapX(playerOf(world, kMover), playerOf(world, kEnemy));
        CAPTURE(gap);
        CHECK(gap > 2.0f);
        CAPTURE(overlaps.firstTick);
        CHECK(overlaps.count == 0);
        CHECK(playerOf(world, kEnemy).origin.x > front.x + 50.0f); // the front player did run
    }
}

// Criterion A1 P9 and the worry "overlapping players stay locked together": two players that
// overlap do not block each other until they are apart. After that they block again.
TEST_CASE("block: players that overlap pass through each other until apart and block after") {
    const MapData map = flatMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());
    placeOnGround(world, kMover, {0.0f, 0.0f, 24.0f});
    placeOnGround(world, kEnemy, {10.0f, 0.0f, 24.0f});
    const PlayerState start = playerOf(world, kEnemy);
    REQUIRE(overlapCount(world) == 1);

    // Out of the box of B, along +X.
    BrokenTicks pushes;
    BrokenTicks stalls; // ticks on which M.origin.x does not grow
    int apartTick = 0;
    for (int tick = 1; tick <= 100 && apartTick == 0; ++tick) {
        const float lastX = playerOf(world, kMover).origin.x;
        advance(world, kMover, forwardCmd(0.0f));
        stalls.add(tick, playerOf(world, kMover).origin.x <= lastX);
        pushes.add(tick, !hasSameMotion(playerOf(world, kEnemy), start));
        if (overlapCount(world) == 0) {
            apartTick = tick;
        }
    }
    INFO("M when apart: ", text(playerOf(world, kMover)));
    REQUIRE(apartTick > 0);
    CAPTURE(stalls.firstTick);
    CHECK(stalls.count == 0);
    CHECK(playerOf(world, kMover).origin.x > start.origin.x); // M left on the east side

    // Back toward B, along -X.
    BrokenTicks overlaps;
    for (int tick = 1; tick <= 250; ++tick) {
        advance(world, kMover, forwardCmd(180.0f));
        overlaps.add(tick, overlapCount(world) > 0);
        pushes.add(tick, !hasSameMotion(playerOf(world, kEnemy), start));
    }
    INFO("M at the end: ", text(playerOf(world, kMover)));
    CHECK(touchesAlongX(playerOf(world, kEnemy), playerOf(world, kMover)));
    CAPTURE(overlaps.firstTick);
    CHECK(overlaps.count == 0);
    CAPTURE(pushes.firstTick);
    CHECK(pushes.count == 0);
}
