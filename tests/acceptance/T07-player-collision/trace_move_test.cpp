#include <doctest/doctest.h>

#include "players.h"

#include <vector>

using namespace p341;
using namespace movement;
using namespace players;

namespace {

// Slot 5 stands here in the tests of this file: the middle of the room, far from both spawn
// points. Its box is X and Y -15 to 15, Z 0 to 56.
constexpr glm::vec3 kCentre(0.0f, 0.0f, 24.0f);
constexpr glm::vec3 kRay(0.0f);

} // namespace

// Criterion R1: a player box stops a trace as a brush of the same size does (PLAN 7 "behaves like
// map geometry"). Map 1 holds slot 5 at kCentre, map 2 a brush in its place.
TEST_CASE("trace move: a player box stops a trace like a brush of the same size") {
    const MapData playerMap = flatMap();
    const MapData brushMap = roomMap(box(kCentre + kPlayerMins, kCentre + kPlayerMaxs));
    World world;
    loadWorld(world, playerMap, neutralMatchConfig());
    placeOnGround(world, kEnemy, kCentre);

    struct Row {
        const char *name;
        bool isRay;
        glm::vec3 from;
        glm::vec3 to;
        glm::vec3 normal; // zero: the row is a miss
    };
    const glm::vec3 west(-1.0f, 0.0f, 0.0f);
    const glm::vec3 east(1.0f, 0.0f, 0.0f);
    const glm::vec3 south(0.0f, -1.0f, 0.0f);
    const glm::vec3 north(0.0f, 1.0f, 0.0f);
    const glm::vec3 up(0.0f, 0.0f, 1.0f);
    const glm::vec3 miss(0.0f);

    std::vector<Row> rows;
    // The rows that fit the player box and the ray. No row aims at an edge of the box.
    for (const bool isRay : {false, true}) {
        rows.push_back({"west side", isRay, {-100.0f, 4.0f, 40.0f}, {100.0f, 4.0f, 40.0f}, west});
        rows.push_back({"east side", isRay, {100.0f, -6.0f, 40.0f}, {-100.0f, -6.0f, 40.0f}, east});
        rows.push_back({"south side", isRay, {3.0f, -100.0f, 40.0f}, {3.0f, 100.0f, 40.0f}, south});
        rows.push_back(
            {"north side", isRay, {-7.0f, 100.0f, 40.0f}, {-7.0f, -100.0f, 40.0f}, north});
        rows.push_back({"top", isRay, {5.0f, -4.0f, 200.0f}, {5.0f, -4.0f, 30.0f}, up});
        rows.push_back({"diagonal", isRay, {-100.0f, -40.0f, 40.0f}, {100.0f, 30.0f, 50.0f}, west});
        rows.push_back({"miss", isRay, {-100.0f, 60.0f, 40.0f}, {100.0f, 60.0f, 40.0f}, miss});
    }
    // A start that touches the west side: the moving box with its east face on it, the ray on it.
    rows.push_back({"touch, in", false, {-30.0f, 2.0f, 40.0f}, {0.0f, 2.0f, 40.0f}, west});
    rows.push_back({"touch, away", false, {-30.0f, 2.0f, 40.0f}, {-60.0f, 2.0f, 40.0f}, miss});
    rows.push_back({"touch, in", true, {-15.0f, 2.0f, 40.0f}, {15.0f, 2.0f, 40.0f}, west});
    rows.push_back({"touch, away", true, {-15.0f, 2.0f, 40.0f}, {-45.0f, 2.0f, 40.0f}, miss});

    for (const Row &row : rows) {
        CAPTURE(row.name);
        CAPTURE(row.isRay);
        const glm::vec3 mins = row.isRay ? kRay : kPlayerMins;
        const glm::vec3 maxs = row.isRay ? kRay : kPlayerMaxs;
        const bool isHit = row.normal != miss;

        // The brush gives what the row says, so the row tests what its name says.
        const Trace brush = traceBox(brushMap, row.from, row.to, mins, maxs);
        INFO("brush: fraction ", brush.fraction, ", end ", vec(brush.end), ", normal ",
             vec(brush.normal));
        REQUIRE((brush.fraction < 1.0f) == isHit);
        REQUIRE(glm::distance(brush.normal, row.normal) <= 0.001f);
        REQUIRE_FALSE(brush.startSolid);

        const MoveTrace move =
            traceMove(playerMap, world.state(), kMover, row.from, row.to, mins, maxs);
        INFO("player: fraction ", move.trace.fraction, ", end ", vec(move.trace.end), ", normal ",
             vec(move.trace.normal));
        CHECK(isNear(move.trace.fraction, brush.fraction, 0.0001f));
        CHECK(glm::distance(move.trace.end, brush.end) <= 0.001f);
        CHECK(glm::distance(move.trace.normal, brush.normal) <= 0.001f);
        CHECK(move.trace.brush == -1);
        CHECK_FALSE(move.trace.startSolid);
        CHECK(move.player == (isHit ? kEnemy : kNone));
    }
}

// Criterion R2: who blocks a trace (ADR 6.5), and the worry "a dead player still blocks". The room
// holds one wall, X 200 to 210.
TEST_CASE("trace move: only another living player that is clear at the start stops a trace") {
    const MapData map = roomMap(box({200.0f, -100.0f, 0.0f}, {210.0f, 100.0f, 200.0f}));
    const int wallBrush = static_cast<int>(map.brushes.size()) - 1;
    World world;
    loadWorld(world, map, neutralMatchConfig());
    placeOnGround(world, kEnemy, kCentre);
    const WorldState state = world.state();

    // A trace of the player box along +X, through the box of slot 5.
    const glm::vec3 from(-100.0f, 0.0f, 40.0f);
    const glm::vec3 to(100.0f, 0.0f, 40.0f);
    const auto through = [&](const WorldState &given, int slot, glm::vec3 start) {
        return traceMove(map, given, slot, start, to, kPlayerMins, kPlayerMaxs);
    };

    SUBCASE("slot 5 stops the trace of slot 0") {
        const MoveTrace move = through(state, kMover, from);
        CHECK(move.player == kEnemy);
        CHECK(move.trace.fraction < 1.0f);
    }
    SUBCASE("the box of the moving slot itself does not") {
        const MoveTrace move = through(state, kEnemy, from);
        CHECK(move.player == kNone);
        CHECK(move.trace.fraction == 1.0f);
    }
    SUBCASE("a dead player does not") {
        WorldState dead = state;
        dead.players[kEnemy].alive = false;
        const MoveTrace move = through(dead, kMover, from);
        CHECK(move.player == kNone);
        CHECK(move.trace.fraction == 1.0f);
    }
    SUBCASE("an inactive slot does not") {
        WorldState inactive = state;
        inactive.players[kEnemy].active = false;
        const MoveTrace move = through(inactive, kMover, from);
        CHECK(move.player == kNone);
        CHECK(move.trace.fraction == 1.0f);
    }
    SUBCASE("a player that overlaps the moving box at the start does not") {
        const MoveTrace move = through(state, kMover, {-20.0f, 0.0f, 40.0f});
        CHECK(move.player == kNone);
        CHECK(move.trace.fraction == 1.0f);
    }
    SUBCASE("a crouched player stops a trace from above at its crouched top") {
        WorldState crouched = state;
        crouched.players[kEnemy].crouched = true;
        const MoveTrace move = traceMove(map, crouched, kMover, {4.0f, -3.0f, 200.0f},
                                         {4.0f, -3.0f, 30.0f}, kPlayerMins, kPlayerMaxs);
        CHECK(move.player == kEnemy);
        const float top = kCentre.z + kPlayerCrouchMaxZ;
        CHECK(isNear(move.trace.end.z, top - kPlayerMins.z + kTraceStopDistance, 0.001f));
    }

    // A trace along -X from the far side of the wall, toward slot 5.
    const glm::vec3 beyondWall(400.0f, 0.0f, 40.0f);
    const glm::vec3 pastCentre(-100.0f, 0.0f, 40.0f);
    SUBCASE("a wall in front of the player stops the trace and gives the traceBox result") {
        const Trace mapOnly = traceBox(map, beyondWall, pastCentre, kPlayerMins, kPlayerMaxs);
        REQUIRE(mapOnly.brush == wallBrush);
        const MoveTrace move =
            traceMove(map, state, kMover, beyondWall, pastCentre, kPlayerMins, kPlayerMaxs);
        CHECK(move.player == kNone);
        CHECK(move.trace.brush == mapOnly.brush);
        CHECK(move.trace.fraction == mapOnly.fraction);
        CHECK(move.trace.end == mapOnly.end);
        CHECK(move.trace.normal == mapOnly.normal);
        CHECK(move.trace.startSolid == mapOnly.startSolid);
    }
    SUBCASE("a player in front of the wall stops the trace") {
        WorldState inFront = state;
        inFront.players[kEnemy].origin = glm::vec3(300.0f, 0.0f, 24.0f);
        const MoveTrace move =
            traceMove(map, inFront, kMover, beyondWall, pastCentre, kPlayerMins, kPlayerMaxs);
        CHECK(move.player == kEnemy);
        CHECK(move.trace.brush == -1);
        // The west face of the moving box stops at the east face of the player, X 315.
        CHECK(isNear(move.trace.end.x, 315.0f - kPlayerMins.x + kTraceStopDistance, 0.001f));
    }
}
