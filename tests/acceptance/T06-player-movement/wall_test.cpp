#include <doctest/doctest.h>

#include "movement.h"

#include <cmath>

using namespace p341;
using namespace movement;

// The east wall and the north wall of flat.map stand at 1024, so the origin of a player that
// touches one of them is at 1009.

// Criterion R19 and the worry "sticks on a wall".
TEST_CASE("wall: an airborne player slides along a wall and keeps the speed along it") {
    const MapData map = flatMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());

    placeInAir(world, {980.0f, 0.0f, 300.0f}, {200.0f, 200.0f, 0.0f});
    for (int tick = 1; tick <= 30; ++tick) {
        advance(world, idleCmd());
    }
    const PlayerState &end = playerOf(world);
    INFO(text(end));
    CHECK(std::abs(end.velocity.x) <= 1.0f);
    CHECK(isNear(end.velocity.y, 200.0f, 0.5f));
    CHECK(end.origin.x <= 1009.0f);
}

// Criterion R20.
TEST_CASE("wall: an airborne player stops in a corner and keeps falling") {
    const MapData map = flatMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());

    placeInAir(world, {980.0f, 980.0f, 300.0f}, {200.0f, 200.0f, 0.0f});
    for (int tick = 1; tick <= 40; ++tick) {
        advance(world, idleCmd());
    }
    const PlayerState &end = playerOf(world);
    INFO(text(end));
    CHECK(std::abs(end.velocity.x) <= 1.0f);
    CHECK(std::abs(end.velocity.y) <= 1.0f);
    CHECK(end.velocity.z < 0.0f);
}

// The worry "sticks on a wall", on the ground. No criterion of plan.md covers it. The player runs
// into the east wall at 45 degrees and holds forward. The PLAN 6 formulas clip only the part of
// the velocity that points into the wall, so the player runs north along it at more than
// maxSpeed x cos(45). A player that sticks stays near Y 109, where it met the wall.
TEST_CASE("wall: a grounded player that runs into a wall at 45 degrees slides along it") {
    const MapData map = flatMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());
    const float maxSpeed = world.config().move.maxSpeed;

    placeOnGround(world, {900.0f, 0.0f, 24.0f});
    for (int tick = 1; tick <= 250; ++tick) {
        advance(world, forwardCmd(45.0f));
    }
    const PlayerState &end = playerOf(world);
    INFO(text(end));
    CHECK(isOnFloor(end, 0.0f));
    CHECK(end.origin.x <= 1009.0f);
    CHECK(end.origin.y >= 300.0f);
    CHECK(end.velocity.y >= 0.7f * maxSpeed);
}
