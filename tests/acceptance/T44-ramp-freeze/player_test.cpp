#include <doctest/doctest.h>

#include "ramps.h"

#include <string>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace ramps;

namespace {

constexpr float kMinTravel = 1.0f; // plan.md: "more than 1 unit"
constexpr int kWalkTicks = 25;
constexpr int kJumpTicks = 10;

// `S` of plan.md for the player box on the slope plane of ramp.map.
glm::vec3 slopeStart(const MapData &map, glm::vec3 (*start)(const Contact &)) {
    const Contact slope = touchBelow(map, kRampMiddleX, 0.0f, kPlayerMins, kPlayerMaxs);
    REQUIRE(slope.normal.x < 0.0f); // the ramp rises toward +X
    return start(slope);
}

} // namespace

// Criterion A1 and the worry "a player just behind a ramp plane is frozen". Slot 0 starts at rest
// with its box behind the slope plane by half of the touch depth.
TEST_CASE("touch start: a player just behind the slope plane walks up and down and along the ramp "
          "and jumps") {
    const MapData map = rampMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());
    const glm::vec3 start = slopeStart(map, touchStart);

    struct Row {
        std::string name;
        UserCmd cmd;
        int ticks;
        glm::vec2 wish; // zero: the row is the jump
    };
    const std::vector<Row> rows = {
        {"forward, up the ramp", forwardCmd(0.0f), kWalkTicks, {1.0f, 0.0f}},
        {"forward, down the ramp", forwardCmd(180.0f), kWalkTicks, {-1.0f, 0.0f}},
        {"forward, along the ramp", forwardCmd(90.0f), kWalkTicks, {0.0f, 1.0f}},
        {"jump", buttonCmd(kButtonJump), kJumpTicks, {0.0f, 0.0f}},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        placeOnGround(world, kMover, start);

        BrokenTicks invalid;
        int jumpsOnFirstTick = 0;
        for (int tick = 1; tick <= row.ticks; ++tick) {
            advance(world, kMover, row.cmd);
            invalid.add(tick, !isValid(world));
            if (tick == 1) {
                jumpsOnFirstTick = eventCount(world, EventType::Jump, kMover);
            }
        }
        const PlayerState &end = playerOf(world, kMover);
        INFO("start " << vec(start) << ", end: " << text(end));
        CAPTURE(invalid.firstTick);
        CHECK(invalid.count == 0);

        const bool isJump = row.wish == glm::vec2(0.0f);
        if (isJump) {
            CHECK(jumpsOnFirstTick == 1);
            CHECK(end.origin.z - start.z > kMinTravel);
        } else {
            CHECK(glm::dot(glm::vec2(end.origin - start), row.wish) > kMinTravel);
        }
    }
}

// Criterion R2 and the worry "the touch rule hides a real start inside a brush" (PLAN 7 "inside a
// brush", PLAN 11 "invalid state"). No tick runs.
TEST_CASE("touch start: a restored player is valid at the touch start and invalid at the deep "
          "start") {
    const MapData map = rampMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());

    placeOnGround(world, kMover, slopeStart(map, touchStart));
    CHECK(isValid(world));

    placeOnGround(world, kMover, slopeStart(map, deepStart));
    CHECK_FALSE(isValid(world));
}

// Criterion R3 (PLAN 6, steps 1 and 2): the ground check and the stand-up check read the same
// trace rule. One tick with an empty command.
TEST_CASE("touch start: a player just behind the slope plane is grounded and stands up") {
    const MapData map = rampMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());
    const glm::vec3 start = slopeStart(map, touchStart);

    for (const bool isCrouched : {false, true}) {
        CAPTURE(isCrouched);
        placeOnGround(world, kMover, start, isCrouched);
        advance(world);
        const PlayerState &end = playerOf(world, kMover);
        INFO(text(end));
        CHECK(end.grounded);
        CHECK_FALSE(end.crouched);
    }
}
