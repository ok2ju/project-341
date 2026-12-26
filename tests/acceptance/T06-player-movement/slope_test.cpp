#include <doctest/doctest.h>

#include "sim/trace.h"

#include "movement.h"

#include <cmath>
#include <vector>

using namespace p341;
using namespace movement;

// Criterion A2 and the worry "sticks on a step". Two boxes stand on the floor, each with its front
// face at X 0. The player starts 64 units in front of the face.
TEST_CASE("step: an 18-unit step is climbed and a 19-unit step is not") {
    const MapData map = roomMap(box({0.0f, 100.0f, 0.0f}, {600.0f, 400.0f, 18.0f}) +
                                box({0.0f, -400.0f, 0.0f}, {600.0f, -100.0f, 19.0f}));
    World world;
    loadWorld(world, map, neutralMatchConfig());

    struct Row {
        const char *name;
        float laneY;
        float height;
        bool isClimbed;
    };
    const std::vector<Row> rows = {
        {"18 units", 250.0f, 18.0f, true},
        {"19 units", -250.0f, 19.0f, false},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        placeOnGround(world, {-64.0f - kPlayerMaxs.x, row.laneY, 24.0f});
        for (int tick = 1; tick <= 125; ++tick) {
            advance(world, forwardCmd());
        }
        const PlayerState &end = playerOf(world);
        INFO(text(end));
        if (row.isClimbed) {
            CHECK(isOnFloor(end, row.height)); // origin Z 42
            CHECK(end.origin.x + kPlayerMins.x > 0.0f);
        } else {
            CHECK(isOnFloor(end, 0.0f)); // origin Z 24
            const float front = end.origin.x + kPlayerMaxs.x;
            CHECK(front <= 0.0f);
            CHECK(front >= -kPositionTolerance);
        }
    }
}

// Criterion A3 and the worry "sticks on a ramp". The positions are the ramps and the catwalks of
// PLAN 7: the catwalks are 192 high and start at X -1152 and X 1152.
TEST_CASE("ramp: a player walks up the north ramp and the south ramp of arena01") {
    const MapData map = arenaMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());

    struct Row {
        const char *name;
        glm::vec3 start;
        float yaw;
        float side; // the player ends with side * X above -1100
    };
    const std::vector<Row> rows = {
        {"north", {-1500.0f, 1472.0f, 80.0f}, 0.0f, 1.0f},
        {"south", {1500.0f, -1472.0f, 80.0f}, 180.0f, -1.0f},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        placeInAir(world, row.start);
        for (int tick = 1; tick <= 250 && !playerOf(world).grounded; ++tick) {
            advance(world, idleCmd());
        }
        REQUIRE(playerOf(world).grounded);

        bool isOnCatwalk = false;
        for (int tick = 1; tick <= 400 && !isOnCatwalk; ++tick) {
            advance(world, forwardCmd(row.yaw));
            const PlayerState &now = playerOf(world);
            isOnCatwalk = isOnFloor(now, 192.0f) && row.side * now.origin.x > -1100.0f;
        }
        INFO(text(playerOf(world)));
        CHECK(isOnCatwalk);
    }
}

// Criterion R17. The slope rises 60 degrees, so its normal has Z 0.5, under the 0.7 of PLAN 6.
TEST_CASE("slope: a player slides off a steep slope and is grounded only on the floor") {
    const MapData map = roomMap(wedge(0.0f, 128.0f, 128.0f * std::sqrt(3.0f)));
    const glm::vec3 start(64.0f, 0.0f, 250.0f);
    const Trace slope =
        traceBox(map, start, start - glm::vec3(0.0f, 0.0f, 200.0f), kPlayerMins, kPlayerMaxs);
    REQUIRE(isNear(slope.normal.z, 0.5f, 0.01f));

    World world;
    loadWorld(world, map, neutralMatchConfig());
    placeInAir(world, start);
    int groundedTicksAboveFloor = 0;
    for (int tick = 1; tick <= 500; ++tick) {
        advance(world, idleCmd());
        const PlayerState &now = playerOf(world);
        if (now.grounded && now.origin.z > 24.5f) {
            ++groundedTicksAboveFloor;
        }
    }
    CHECK(groundedTicksAboveFloor == 0);
    INFO(text(playerOf(world)));
    CHECK(isOnFloor(playerOf(world), 0.0f));
}

// Criterion R18 and the worry "sticks on a ramp". The ramp of ramp.map spans X 0 to 256, so its
// middle half is X 64 to 192.
TEST_CASE("ramp: a player keeps the max speed on the middle half of the ramp") {
    const MapData map = rampMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());
    const float maxSpeed = world.config().move.maxSpeed;

    placeOnGround(world, {-300.0f, 0.0f, 24.0f});
    int ticksOnMiddle = 0;
    int badTicks = 0;
    PlayerState firstBad = playerOf(world);
    for (int tick = 1; tick <= 400; ++tick) {
        advance(world, forwardCmd());
        const PlayerState &now = playerOf(world);
        const float back = now.origin.x + kPlayerMins.x;
        const float front = now.origin.x + kPlayerMaxs.x;
        if (back > 192.0f) {
            break;
        }
        if (back >= 64.0f && front <= 192.0f) {
            ++ticksOnMiddle;
            const float speed = glm::length(now.velocity); // 3D
            if (!now.grounded || !isNear(speed, maxSpeed, 0.01f * maxSpeed)) {
                if (badTicks == 0) {
                    firstBad = now;
                }
                ++badTicks;
            }
        }
    }
    CHECK(ticksOnMiddle >= 20);
    INFO("first bad tick: ", text(firstBad));
    CHECK(badTicks == 0);
}
