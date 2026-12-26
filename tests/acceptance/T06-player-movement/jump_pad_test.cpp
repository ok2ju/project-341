#include <doctest/doctest.h>

#include "movement.h"

#include <cmath>
#include <vector>

using namespace p341;
using namespace movement;

// Criterion A4, decisions 30 and 127, and the worry "misses the shelf from the jump pad". The
// positions are PLAN 7: the pad is X -64 to 64, Y 1408 to 1536, and the north shelf is X -192 to
// 192, Y 896 to 1280 with its top at Z 320.
TEST_CASE(
    "jump pad: the pad of arena01 puts a player to rest on the north shelf from three sides") {
    const MapData map = arenaMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());

    struct Row {
        const char *name;
        glm::vec3 start;
        float yaw;
    };
    const std::vector<Row> rows = {
        {"west", {-200.0f, 1472.0f, 24.0f}, 0.0f},
        {"south", {0.0f, 1300.0f, 24.0f}, 90.0f},
        {"east", {150.0f, 1472.0f, 24.0f}, 180.0f},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        placeOnGround(world, row.start);
        int padEvents = 0;
        for (int tick = 1; tick <= 1000; ++tick) {
            advance(world, padEvents == 0 ? forwardCmd(row.yaw) : idleCmd());
            padEvents += eventCount(world, EventType::JumpPad);
        }
        CHECK(padEvents == 1);

        const PlayerState &end = playerOf(world);
        INFO(text(end));
        CHECK(isOnFloor(end, 320.0f)); // origin Z 344
        CHECK(glm::length(end.velocity) <= kSpeedTolerance);
        CHECK(end.origin.x >= -192.0f);
        CHECK(end.origin.x <= 192.0f);
        CHECK(end.origin.y >= 896.0f);
        CHECK(end.origin.y <= 1280.0f);
    }
}

// Criterion R22 and decision 21: the jump pad formula of PLAN 7. The pad stands beside the line
// between the two spawn points. The player walks into it along +X and flies on along +X.
TEST_CASE("jump pad: the velocity makes the target the top of the arc and the event comes once") {
    const glm::vec3 padMins(-32.0f, 268.0f, 0.0f);
    const glm::vec3 padMaxs(32.0f, 332.0f, 64.0f);
    const glm::vec3 target(300.0f, 300.0f, 300.0f);
    const MapData map = roomMap("", jumpPad(padMins, padMaxs, target));
    World world;
    loadWorld(world, map, neutralMatchConfig());
    const float gravity = world.config().move.gravity;

    // The player box overlaps the pad volume. A box that only touches it does not.
    const auto overlapsPad = [&](glm::vec3 origin) {
        return glm::all(glm::lessThan(origin + kPlayerMins, padMaxs)) &&
               glm::all(glm::greaterThan(origin + kPlayerMaxs, padMins));
    };

    // Walk into the pad.
    placeOnGround(world, {-100.0f, 300.0f, 24.0f});
    int earlyPadEvents = 0;
    bool isTouching = false;
    for (int tick = 1; tick <= 200 && !isTouching; ++tick) {
        advance(world, forwardCmd());
        isTouching = overlapsPad(playerOf(world).origin);
        if (!isTouching) {
            earlyPadEvents += eventCount(world, EventType::JumpPad);
        }
    }
    REQUIRE(isTouching);
    CHECK(earlyPadEvents == 0);

    // The first tick of the touch: `p` is the origin after it.
    CHECK(eventCount(world, EventType::JumpPad) == 1);
    const glm::vec3 p = playerOf(world).origin;
    const float time = std::sqrt((target.z - p.z) / (gravity / 2.0f));
    const glm::vec3 expected((target.x - p.x) / time, (target.y - p.y) / time, gravity * time);
    INFO("velocity ", vec(playerOf(world).velocity), ", expected ", vec(expected));
    CHECK(glm::distance(playerOf(world).velocity, expected) <= 0.001f * glm::length(expected));

    // Fly with no input until the landing.
    int touchTicks = 1;
    int latePadEvents = 0;
    glm::vec3 top = p;
    bool hasLanded = false;
    for (int tick = 1; tick <= 400 && !hasLanded; ++tick) {
        advance(world, idleCmd());
        const glm::vec3 origin = playerOf(world).origin;
        touchTicks += overlapsPad(origin) ? 1 : 0;
        latePadEvents += eventCount(world, EventType::JumpPad);
        if (origin.z > top.z) {
            top = origin;
        }
        hasLanded = eventCount(world, EventType::Land) > 0;
    }
    REQUIRE(hasLanded);
    CHECK(touchTicks >= 2); // the touch lasts longer than its first tick
    CHECK(latePadEvents == 0);
    INFO("top of the arc ", vec(top));
    CHECK(isNear(top.z, target.z, 0.5f));
    CHECK(horizontal(top - target) <= 4.0f);

    // Walk back into the pad: a second touch.
    int secondPadEvents = 0;
    for (int tick = 1; tick <= 1000 && secondPadEvents == 0; ++tick) {
        advance(world, forwardCmd(180.0f));
        secondPadEvents += eventCount(world, EventType::JumpPad);
    }
    INFO(text(playerOf(world)));
    CHECK(secondPadEvents == 1);
}
