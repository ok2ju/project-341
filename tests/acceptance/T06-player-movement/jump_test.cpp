#include <doctest/doctest.h>

#include "movement.h"

#include <cmath>
#include <vector>

using namespace p341;
using namespace movement;

// Criterion R15: a jump needs a new press, and `autoHop` lets a held button jump again.
TEST_CASE("jump: a held jump button jumps once and with autoHop again after every landing") {
    const MapData map = flatMap();

    struct Row {
        const char *name;
        bool autoHop;
        int minJumps;
        int maxJumps;
    };
    const std::vector<Row> rows = {
        {"autoHop off", false, 1, 1},
        {"autoHop on", true, 3, 300},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        MatchConfig config = neutralMatchConfig();
        config.move.autoHop = row.autoHop;
        World world;
        loadWorld(world, map, config);
        placeOnGround(world, kStart);

        int jumps = 0;
        for (int tick = 1; tick <= 300; ++tick) {
            advance(world, buttonCmd(kButtonJump));
            jumps += eventCount(world, EventType::Jump);
        }
        CHECK(jumps >= row.minJumps);
        CHECK(jumps <= row.maxJumps);
    }
}

// Criterion R16: PLAN 6, step 2. A player that moves up and away from the floor is not grounded.
TEST_CASE("jump: a player on the floor that moves up is not grounded and emits no event") {
    const MapData map = flatMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());
    advance(world, idleCmd()); // the first tick of the round, which emits MatchPhase

    placeOnGround(world, kStart, {0.0f, 0.0f, 100.0f});
    advance(world, idleCmd());
    const PlayerState &end = playerOf(world);
    INFO(text(end));
    CHECK_FALSE(end.grounded);
    CHECK(end.origin.z > kStart.z);
    CHECK(world.events().empty());
}

// Criterion R21: the aircontrol formula of PLAN 6. One tick with yaw 10 turns a velocity of 400
// by 0.8485 degrees and keeps its length. 400 is too fast for the air acceleration to add speed.
TEST_CASE("jump: air control turns the velocity toward the yaw and keeps the speed") {
    const MapData map = flatMap();

    // The velocity after one airborne tick with yaw 10 and `forward` 1.
    const auto velocityAfter = [&map](float airControl, float right) {
        MatchConfig config = neutralMatchConfig();
        config.move.airControl = airControl;
        World world;
        loadWorld(world, map, config);
        placeInAir(world, {-512.0f, 0.0f, 300.0f}, {400.0f, 0.0f, 0.0f});
        advance(world, moveCmd(10.0f, 1.0f, right));
        return playerOf(world).velocity;
    };
    const auto directionOf = [](glm::vec3 v) { return glm::degrees(std::atan2(v.y, v.x)); };

    const glm::vec3 strong = velocityAfter(150.0f, 0.0f);
    INFO("airControl 150: ", vec(strong));
    CHECK(isNear(horizontal(strong), 400.0f, kSpeedTolerance));
    CHECK(isNear(directionOf(strong), 0.8485f, 0.01f));

    const glm::vec3 none = velocityAfter(0.0f, 0.0f);
    INFO("airControl 0: ", vec(none));
    CHECK(isNear(directionOf(none), 0.0f, 0.01f));

    // Air control needs `right` 0.
    const glm::vec3 strafe = velocityAfter(150.0f, 1.0f);
    const glm::vec3 plainStrafe = velocityAfter(0.0f, 1.0f);
    INFO("right 1: airControl 150 ", vec(strafe), ", airControl 0 ", vec(plainStrafe));
    CHECK(glm::distance(strafe, plainStrafe) <= kSpeedTolerance);
}
