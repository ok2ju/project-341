#include <doctest/doctest.h>

#include "movement.h"

#include <algorithm>
#include <cmath>

using namespace p341;
using namespace movement;

// Criterion A1 and the worry "loses speed on a landing jump". The numbers are the rows of the
// test table in PLAN 6. The walk speed is [tune] and comes from the default MatchConfig.
TEST_CASE("table: every row of the PLAN 6 test table") {
    const MapData map = flatMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());

    SUBCASE("rest to 320 takes 19 ticks") {
        placeOnGround(world, kStart);
        int reachedAt = 0;
        for (int tick = 1; tick <= 40 && reachedAt == 0; ++tick) {
            advance(world, forwardCmd());
            if (speedOf(world) >= 319.99f) {
                reachedAt = tick;
            }
        }
        CHECK(reachedAt >= 18);
        CHECK(reachedAt <= 20);
    }

    SUBCASE("320 to rest takes 45 ticks") {
        placeOnGround(world, kStart, {320.0f, 0.0f, 0.0f});
        int stoppedAt = 0;
        for (int tick = 1; tick <= 90 && stoppedAt == 0; ++tick) {
            advance(world, idleCmd());
            if (speedOf(world) <= kSpeedTolerance) {
                stoppedAt = tick;
            }
        }
        CHECK(stoppedAt >= 44);
        CHECK(stoppedAt <= 46);
    }

    SUBCASE("a jump is 45.56 units high and lasts 85 ticks") {
        placeOnGround(world, kStart);
        float top = kStart.z;
        int jumpTick = 0;
        int landTick = 0;
        for (int tick = 1; tick <= 170 && landTick == 0; ++tick) {
            advance(world, tick == 1 ? buttonCmd(kButtonJump) : idleCmd());
            top = std::max(top, playerOf(world).origin.z);
            if (jumpTick == 0 && eventCount(world, EventType::Jump) > 0) {
                jumpTick = tick;
            }
            if (eventCount(world, EventType::Land) > 0) {
                landTick = tick;
            }
        }
        REQUIRE(jumpTick == 1);
        REQUIRE(landTick > 0);

        const float height = top - kStart.z;
        CHECK(height >= 45.56f - 0.1f);
        CHECK(height <= 45.56f + 0.1f);

        const int duration = landTick - jumpTick + 1; // both ticks counted
        CHECK(duration >= 84);
        CHECK(duration <= 86);
    }

    SUBCASE("60 airborne ticks at the best strafe angle from 320 give 447.6") {
        placeInAir(world, {-512.0f, 0.0f, 300.0f}, {320.0f, 0.0f, 0.0f});
        bool isAirborne = true;
        for (int tick = 1; tick <= 60; ++tick) {
            const glm::vec3 velocity = playerOf(world).velocity;
            const float direction = std::atan2(velocity.y, velocity.x);
            const float lead = std::acos(317.44f / horizontal(velocity));
            advance(world, forwardCmd(glm::degrees(direction + lead)));
            isAirborne = isAirborne && !playerOf(world).grounded;
        }
        CHECK(isAirborne);
        const float speed = speedOf(world);
        CHECK(speed >= 447.6f * 0.99f);
        CHECK(speed <= 447.6f * 1.01f);
    }

    SUBCASE("a jump on the tick after the landing loses no horizontal speed") {
        placeInAir(world, {-512.0f, 0.0f, 100.0f}, {400.0f, 0.0f, 0.0f});
        float speedBeforeLanding = 0.0f;
        int landTick = 0;
        for (int tick = 1; tick <= 200 && landTick == 0; ++tick) {
            const float speedBeforeTick = speedOf(world);
            advance(world, idleCmd());
            if (eventCount(world, EventType::Land) > 0) {
                landTick = tick;
                speedBeforeLanding = speedBeforeTick;
            }
        }
        REQUIRE(landTick > 0);
        // PLAN 6, step 5: the air has no friction.
        CHECK(isNear(speedBeforeLanding, 400.0f, kSpeedTolerance));

        advance(world, buttonCmd(kButtonJump));
        CHECK(eventCount(world, EventType::Jump) == 1);
        const float speedAfterJump = speedOf(world);
        CAPTURE(speedBeforeLanding);
        CAPTURE(speedAfterJump);
        CHECK(isNear(speedAfterJump, speedBeforeLanding, kSpeedTolerance));
    }

    SUBCASE("forward and walk hold the walk speed") {
        const MatchConfig defaults;
        const float walkSpeed = defaults.move.maxSpeed * defaults.move.walkSpeedFactor;
        placeOnGround(world, kStart);
        int ticksOutside = 0;
        float worstSpeed = walkSpeed;
        for (int tick = 1; tick <= 375; ++tick) {
            advance(world, forwardCmd(0.0f, kButtonWalk));
            const float speed = speedOf(world);
            if (tick >= 250 && !isNear(speed, walkSpeed, 1.0f)) {
                ++ticksOutside;
                worstSpeed = speed;
            }
        }
        CAPTURE(walkSpeed);
        CAPTURE(worstSpeed);
        CHECK(ticksOutside == 0);
    }
}
