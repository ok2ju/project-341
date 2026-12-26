#include <doctest/doctest.h>

#include "players.h"

#include <vector>

using namespace p341;
using namespace movement;
using namespace players;

// The rules of PLAN 7 "Player collision" for a player above another player. `M` is slot 0 and `B`
// is slot 5. Every map is the flat room.

// Criterion A1 P4 and the worry "a landing creates overlap": the top of a player box is ground.
TEST_CASE("stand: a player that falls onto another player lands on its head and rests there") {
    struct Row {
        const char *name;
        bool crouched;
    };
    const std::vector<Row> rows = {
        {"B stands", false},
        {"B is crouched", true},
    };
    const MapData map = flatMap();
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World world;
        loadWorld(world, map, neutralMatchConfig());
        placeOnGround(world, kEnemy, playerOf(world, kEnemy).origin, row.crouched);
        const PlayerState start = playerOf(world, kEnemy);
        placeInAir(world, kMover, headOf(start) + glm::vec3(0.0f, 0.0f, 50.0f));

        Commands cmds{};
        cmds[kEnemy] = buttonCmd(row.crouched ? kButtonCrouch : std::uint16_t{0});
        BrokenTicks overlaps;
        BrokenTicks pushes;
        int lands = 0;
        for (int tick = 1; tick <= 125; ++tick) {
            world.tick(cmds);
            overlaps.add(tick, overlapCount(world) > 0);
            pushes.add(tick, !hasSameMotion(playerOf(world, kEnemy), start));
            lands += eventCount(world, EventType::Land, kMover);
        }
        const PlayerState &mover = playerOf(world, kMover);
        INFO("M: ", text(mover));
        INFO("B: ", text(playerOf(world, kEnemy)));
        CHECK(playerOf(world, kEnemy).crouched == row.crouched);
        CHECK(isOnHead(mover, playerOf(world, kEnemy)));
        CHECK(glm::length(mover.velocity) <= kSpeedTolerance);
        CHECK(lands == 1);
        CAPTURE(overlaps.firstTick);
        CHECK(overlaps.count == 0);
        CAPTURE(pushes.firstTick);
        CHECK(pushes.count == 0);
    }
}

// Criterion A1 P5 and the worry "a player is carried": the lower player walks away, and the upper
// player stays in place and falls.
TEST_CASE("stand: a player on the head of another player is not carried and falls when it leaves") {
    const MapData map = flatMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());
    const PlayerState below = playerOf(world, kEnemy);
    placeOnGround(world, kMover, headOf(below));
    const glm::vec3 start = playerOf(world, kMover).origin;

    BrokenTicks overlaps;
    BrokenTicks drifts; // ticks on which M is more than 0.1 from its start in X or Y
    int lands = 0;
    for (int tick = 1; tick <= 250; ++tick) {
        advance(world, kEnemy, forwardCmd(0.0f)); // B runs along +X
        const PlayerState &mover = playerOf(world, kMover);
        if (tick == 1) {
            INFO("M after the first tick: ", text(mover));
            CHECK(isOnHead(mover, playerOf(world, kEnemy))); // M does start at rest on B
        }
        overlaps.add(tick, overlapCount(world) > 0);
        drifts.add(tick, !isNear(mover.origin.x, start.x, kPositionTolerance) ||
                             !isNear(mover.origin.y, start.y, kPositionTolerance));
        lands += eventCount(world, EventType::Land, kMover);
    }
    INFO("M: ", text(playerOf(world, kMover)));
    INFO("B: ", text(playerOf(world, kEnemy)));
    CAPTURE(drifts.firstTick);
    CHECK(drifts.count == 0);
    CHECK(isOnFloor(playerOf(world, kMover), 0.0f));
    CHECK(lands == 1);
    CHECK(playerOf(world, kEnemy).origin.x > below.origin.x + 300.0f);
    CAPTURE(overlaps.firstTick);
    CHECK(overlaps.count == 0);
}

// Criterion A1 P7, PLAN 6 step 1 and the worry "a stand-up creates overlap": a blocked stand-up
// stays crouched.
TEST_CASE("stand: a crouched player stays crouched while a player rests on its head") {
    const MapData map = flatMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());
    placeOnGround(world, kMover, {0.0f, 0.0f, 24.0f}, true);

    SUBCASE("slot 5 rests on the head of slot 0") {
        placeOnGround(world, kEnemy, headOf(playerOf(world, kMover)));
        BrokenTicks overlaps;
        BrokenTicks standUps;
        for (int tick = 1; tick <= 50; ++tick) {
            advance(world);
            overlaps.add(tick, overlapCount(world) > 0);
            standUps.add(tick, !playerOf(world, kMover).crouched);
        }
        INFO("slot 0: ", text(playerOf(world, kMover)));
        INFO("slot 5: ", text(playerOf(world, kEnemy)));
        CAPTURE(standUps.firstTick);
        CHECK(standUps.count == 0);
        CAPTURE(overlaps.firstTick);
        CHECK(overlaps.count == 0);
        CHECK(isOnHead(playerOf(world, kEnemy), playerOf(world, kMover)));
    }
    SUBCASE("control: with slot 5 on its spawn point, slot 0 stands after the first tick") {
        advance(world);
        CHECK_FALSE(playerOf(world, kMover).crouched);
    }
}

namespace {

// The pad of the landing test stands on the floor, away from the line between the spawn points.
// Its target is the pad centre + (200, 0, 224), so the flight goes along +X.
constexpr glm::vec3 kPadMins(-432.0f, 268.0f, 0.0f);
constexpr glm::vec3 kPadMaxs(-368.0f, 332.0f, 16.0f);
constexpr glm::vec3 kPadTarget(-200.0f, 300.0f, 232.0f);
constexpr glm::vec3 kWalkStart(-500.0f, 300.0f, 24.0f); // west of the pad

// One tick of the flight: M holds forward until the pad throws it, then sends empty commands.
// Returns true from the tick of the JumpPad event on.
bool flightTick(World &world, bool wasThrown) {
    advance(world, kMover, wasThrown ? UserCmd{} : forwardCmd(0.0f));
    return wasThrown || eventCount(world, EventType::JumpPad, kMover) > 0;
}

} // namespace

// Criterion A1 P8 and the worry "a landing creates overlap": a jump pad flight is normal movement,
// so it lands on a player that stands under its end. Run 1 finds where the flight comes down to
// head height, run 2 puts B there.
TEST_CASE("stand: a jump pad flight that comes down on a player lands on its head") {
    const MapData map = roomMap("", jumpPad(kPadMins, kPadMaxs, kPadTarget));
    // The origin Z of a player on the head of B, with B standing on the floor at origin Z 24.
    const float headHeight = 24.0f + kPlayerMaxs.z - kPlayerMins.z;

    glm::vec3 above(0.0f); // M on its first falling tick at head height or below, with B far away
    {
        World world;
        loadWorld(world, map, neutralMatchConfig());
        placeOnGround(world, kMover, kWalkStart);
        bool wasThrown = false;
        bool isDown = false;
        for (int tick = 1; tick <= 400 && !isDown; ++tick) {
            wasThrown = flightTick(world, wasThrown);
            const PlayerState &mover = playerOf(world, kMover);
            isDown = wasThrown && !mover.grounded && mover.velocity.z < 0.0f &&
                     mover.origin.z <= headHeight + kPositionTolerance;
            above = mover.origin;
        }
        INFO("M: ", text(playerOf(world, kMover)));
        REQUIRE(isDown);
    }

    World world;
    loadWorld(world, map, neutralMatchConfig());
    placeOnGround(world, kMover, kWalkStart);
    placeOnGround(world, kEnemy, {above.x, above.y, 24.0f});
    const PlayerState start = playerOf(world, kEnemy);

    BrokenTicks overlaps;
    BrokenTicks pushes;
    int onHeadTicks = 0;
    bool wasThrown = false;
    for (int tick = 1; tick <= 400; ++tick) {
        wasThrown = flightTick(world, wasThrown);
        const PlayerState &mover = playerOf(world, kMover);
        overlaps.add(tick, overlapCount(world) > 0);
        pushes.add(tick, !hasSameMotion(playerOf(world, kEnemy), start));
        if (mover.grounded && mover.origin.z > headHeight - kPositionTolerance) {
            ++onHeadTicks;
        }
    }
    INFO("M: ", text(playerOf(world, kMover)));
    INFO("B: ", text(start));
    CHECK(wasThrown);
    CHECK(onHeadTicks > 0);
    CAPTURE(overlaps.firstTick);
    CHECK(overlaps.count == 0);
    CAPTURE(pushes.firstTick);
    CHECK(pushes.count == 0);
}
