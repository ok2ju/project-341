#include <doctest/doctest.h>

#include "movement.h"

#include <cstddef>
#include <cstdint>
#include <vector>

using namespace p341;
using namespace movement;

// Criterion R12 and decision 179: crouch wins over walk.
TEST_CASE("crouch: forward and crouch hold the crouch speed with and without walk") {
    const MapData map = flatMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());
    const float crouchSpeed = world.config().move.maxSpeed * world.config().move.crouchSpeedFactor;

    struct Row {
        const char *name;
        std::uint16_t buttons;
    };
    const std::vector<Row> rows = {
        {"crouch", kButtonCrouch},
        {"crouch and walk", kCrouchAndWalk},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        placeOnGround(world, kStart);
        int ticksOutside = 0;
        float worstSpeed = crouchSpeed;
        for (int tick = 1; tick <= 375; ++tick) {
            advance(world, forwardCmd(0.0f, row.buttons));
            const float speed = speedOf(world);
            if (tick >= 250 && !isNear(speed, crouchSpeed, 1.0f)) {
                ++ticksOutside;
                worstSpeed = speed;
            }
        }
        CAPTURE(crouchSpeed);
        CAPTURE(worstSpeed);
        CHECK(ticksOutside == 0);
        CHECK(playerOf(world).crouched);
    }
}

// Criterion R13. A beam crosses the room from X 0 to X 128 with its underside 44 above the floor.
// The standing box is 56 high and the crouched box is 40 high (PLAN 5).
TEST_CASE("crouch: a crouched player passes under a beam and stands up only past it") {
    const float beamMaxX = 128.0f;
    const MapData map = roomMap(box({0.0f, -256.0f, 44.0f}, {beamMaxX, 256.0f, 76.0f}));
    World world;
    loadWorld(world, map, neutralMatchConfig());

    SUBCASE("a standing player stops in front of the beam") {
        placeOnGround(world, {-100.0f, 0.0f, 24.0f});
        for (int tick = 1; tick <= 125; ++tick) {
            advance(world, forwardCmd());
        }
        const PlayerState &end = playerOf(world);
        INFO(text(end));
        const float front = end.origin.x + kPlayerMaxs.x;
        CHECK(front <= 0.0f);
        CHECK(front >= -kPositionTolerance);
        CHECK_FALSE(end.crouched);
    }

    SUBCASE("a crouched player passes, stays crouched under the beam and stands up past it") {
        placeOnGround(world, {-40.0f, 0.0f, 24.0f});
        for (int tick = 1; tick <= 400 && playerOf(world).origin.x < 50.0f; ++tick) {
            advance(world, forwardCmd(0.0f, kButtonCrouch));
        }
        INFO(text(playerOf(world)));
        REQUIRE(playerOf(world).origin.x >= 50.0f);
        REQUIRE(playerOf(world).origin.x < 100.0f);
        REQUIRE(playerOf(world).crouched);

        // The crouch button is released from here on. Crouch is updated first in a tick (PLAN 6),
        // so the place of the player before the tick decides. The 2 units around the end of the
        // beam are not judged.
        int standingTicksUnder = 0;
        bool isPast = false;
        bool standsPast = false;
        for (int tick = 1; tick <= 400 && !isPast; ++tick) {
            const float back = playerOf(world).origin.x + kPlayerMins.x;
            advance(world, forwardCmd());
            const bool isCrouched = playerOf(world).crouched;
            if (back < beamMaxX - 1.0f) {
                standingTicksUnder += isCrouched ? 0 : 1;
            } else if (back > beamMaxX + 1.0f) {
                isPast = true;
                standsPast = !isCrouched;
            }
        }
        INFO(text(playerOf(world)));
        CHECK(standingTicksUnder == 0);
        CHECK(isPast);
        CHECK(standsPast);
    }
}

// Criterion R14 and decision 117: walk and crouch change the wish speed on the ground only.
TEST_CASE("crouch: walk and crouch change nothing in the air") {
    const MapData map = flatMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());

    const auto velocities = [&world](std::uint16_t buttons) {
        placeInAir(world, {-512.0f, 0.0f, 300.0f}, {200.0f, 0.0f, 0.0f});
        std::vector<glm::vec3> result;
        for (int tick = 1; tick <= 30; ++tick) {
            advance(world, forwardCmd(45.0f, buttons));
            result.push_back(playerOf(world).velocity);
        }
        return result;
    };
    const std::vector<glm::vec3> plain = velocities(0);
    const std::vector<glm::vec3> walk = velocities(kButtonWalk);
    const std::vector<glm::vec3> crouch = velocities(kButtonCrouch);

    // The air acceleration did turn the velocity toward the yaw.
    CHECK(plain.back().y > 10.0f);

    int differences = 0;
    for (std::size_t i = 0; i < plain.size(); ++i) {
        if (glm::distance(plain[i], walk[i]) > kSpeedTolerance ||
            glm::distance(plain[i], crouch[i]) > kSpeedTolerance) {
            ++differences;
        }
    }
    INFO("plain ", vec(plain.back()), ", walk ", vec(walk.back()), ", crouch ", vec(crouch.back()));
    CHECK(differences == 0);
}
