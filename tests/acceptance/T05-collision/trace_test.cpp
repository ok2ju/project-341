#include <doctest/doctest.h>

#include "map/map.h"
#include "sim/trace.h"

#include "collision_maps.h"

#include <glm/glm.hpp>

#include <cmath>
#include <string>
#include <vector>

using namespace p341;
using namespace collision;

namespace {

constexpr float kStop = kTraceStopDistance;

// Checks a trace that must hit. The fraction follows from the stop point.
void checkHit(const MapData &map, glm::vec3 from, glm::vec3 to, glm::vec3 mins, glm::vec3 maxs,
              glm::vec3 end, glm::vec3 normal, int brush) {
    const Trace trace = traceBox(map, from, to, mins, maxs);
    INFO("got: ", text(trace));
    INFO("expected: end ", vec(end), ", normal ", vec(normal), ", brush ", brush);
    CHECK(std::abs(trace.fraction - glm::distance(from, end) / glm::distance(from, to)) <=
          0.00001f);
    CHECK(glm::distance(trace.end, end) <= 0.001f);
    CHECK(glm::distance(trace.normal, normal) <= 0.001f);
    CHECK(trace.brush == brush);
    CHECK_FALSE(trace.startSolid);
}

// Checks a trace whose five fields are known exactly.
void checkExact(const MapData &map, glm::vec3 from, glm::vec3 to, glm::vec3 mins, glm::vec3 maxs,
                const Trace &expected) {
    const Trace trace = traceBox(map, from, to, mins, maxs);
    INFO("got: ", text(trace));
    INFO("expected: ", text(expected));
    CHECK(isSame(trace, expected));
}

Trace noHit(glm::vec3 to) { return {.fraction = 1.0f, .end = to}; }

Trace startInside(glm::vec3 from, int brush) {
    return {.fraction = 0.0f, .end = from, .brush = brush, .startSolid = true};
}

} // namespace

// Criterion A1. A trace with the end `hitEnd` hits. The rows "clear" pass the same edge or corner
// at a distance of 1 or 2 units.
TEST_CASE("trace: the player box stops at a floor and a wall and a ramp and an edge and a corner") {
    const MapData ramp = rampMap();
    const MapData pillar = pillarMap();
    const glm::vec3 slope = glm::normalize(glm::vec3(-1.0f, 0.0f, 2.0f));
    const glm::vec3 side = glm::normalize(glm::vec3(1.0f, -1.0f, 0.0f));

    // Ramp at X 128: the low corner of the box is at X 143, where the slope is 71.5 high. The
    // stop distance is measured along the normal, so it is kStop / slope.z in Z.
    const float rampZ = 71.5f + 24.0f + kStop / slope.z;
    // Corner at X 78: the side of the pillar is the line x - y = 64. The box adds 15 on each axis.
    const float cornerY = 78.0f - (64.0f + 30.0f) - kStop / side.x;

    struct Row {
        const char *name;
        const MapData &map;
        glm::vec3 from;
        glm::vec3 to;
        bool isHit;
        glm::vec3 hitEnd;
        glm::vec3 normal;
        int brush;
    };
    const std::vector<Row> rows = {
        {"floor",
         ramp,
         {-512.0f, 0.0f, 100.0f},
         {-512.0f, 0.0f, 0.0f},
         true,
         {-512.0f, 0.0f, 24.0f + kStop},
         {0.0f, 0.0f, 1.0f},
         kFloor},
        {"wall",
         ramp,
         {900.0f, 0.0f, 100.0f},
         {1100.0f, 0.0f, 100.0f},
         true,
         {1009.0f - kStop, 0.0f, 100.0f},
         {-1.0f, 0.0f, 0.0f},
         kEastWall},
        {"ramp",
         ramp,
         {128.0f, 0.0f, 300.0f},
         {128.0f, 0.0f, 24.0f},
         true,
         {128.0f, 0.0f, rampZ},
         slope,
         kRamp},
        {"edge, clear", ramp, {400.0f, 0.0f, 154.0f}, {100.0f, 0.0f, 154.0f}, false, {}, {}, -1},
        {"edge, hit",
         ramp,
         {400.0f, 0.0f, 150.0f},
         {100.0f, 0.0f, 150.0f},
         true,
         {271.0f + kStop, 0.0f, 150.0f},
         {1.0f, 0.0f, 0.0f},
         kRamp},
        {"corner, clear",
         pillar,
         {80.0f, -200.0f, 64.0f},
         {80.0f, 200.0f, 64.0f},
         false,
         {},
         {},
         -1},
        {"corner, hit",
         pillar,
         {78.0f, -200.0f, 64.0f},
         {78.0f, 200.0f, 64.0f},
         true,
         {78.0f, cornerY, 64.0f},
         side,
         0},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        if (row.isHit) {
            checkHit(row.map, row.from, row.to, kPlayerMins, kPlayerMaxs, row.hitEnd, row.normal,
                     row.brush);
        } else {
            checkExact(row.map, row.from, row.to, kPlayerMins, kPlayerMaxs, noHit(row.to));
        }
    }
}

// Criterion A2.
TEST_CASE("trace: every row of the trace results table") {
    const MapData map = flatMap();
    const glm::vec3 open(-512.0f, 0.0f, 100.0f);

    SUBCASE("no hit") {
        const glm::vec3 to(-300.0f, 50.0f, 120.0f);
        checkExact(map, open, to, kPlayerMins, kPlayerMaxs, noHit(to));
    }
    SUBCASE("hit") {
        checkHit(map, open, {-512.0f, 0.0f, 0.0f}, kPlayerMins, kPlayerMaxs,
                 {-512.0f, 0.0f, 24.0f + kStop}, {0.0f, 0.0f, 1.0f}, kFloor);
    }
    SUBCASE("a ray starts inside a brush") {
        const glm::vec3 from(-512.0f, 0.0f, -8.0f);
        checkExact(map, from, open, kRay, kRay, startInside(from, kFloor));
    }
    SUBCASE("the player box starts inside a brush") {
        // The origin is above the floor. The low part of the box is in the floor.
        const glm::vec3 from(-512.0f, 0.0f, 10.0f);
        checkExact(map, from, open, kPlayerMins, kPlayerMaxs, startInside(from, kFloor));
    }
    SUBCASE("from equals to in open space") {
        checkExact(map, open, open, kPlayerMins, kPlayerMaxs, noHit(open));
    }
    SUBCASE("from equals to inside a brush") {
        const glm::vec3 from(-512.0f, 0.0f, 10.0f);
        checkExact(map, from, from, kPlayerMins, kPlayerMaxs, startInside(from, kFloor));
    }
}

// Criterion R1. Only the plane from a brush edge and the Z axis separates the box from the
// tetrahedron in the first trace. Without that plane the box stops in open space.
TEST_CASE("trace: the player box passes and hits a slanted edge") {
    const MapData map = tetrahedronMap();
    const glm::vec3 from(200.0f, 200.0f, -10.0f);

    const glm::vec3 clear(85.0f, 85.0f, -10.0f);
    checkExact(map, from, clear, kPlayerMins, kPlayerMaxs, noHit(clear));

    // The edge is the line x + y = 128. The box adds 15 on each axis.
    const glm::vec3 normal = glm::normalize(glm::vec3(1.0f, 1.0f, 0.0f));
    const float stop = 79.0f + kStop * normal.x;
    checkHit(map, from, {60.0f, 60.0f, -10.0f}, kPlayerMins, kPlayerMaxs, {stop, stop, -10.0f},
             normal, 0);
}

// Criterion R2.
TEST_CASE("trace: a ray stops at the floor") {
    checkHit(flatMap(), {-512.0f, 0.0f, 100.0f}, {-512.0f, 0.0f, -8.0f}, kRay, kRay,
             {-512.0f, 0.0f, kStop}, {0.0f, 0.0f, 1.0f}, kFloor);
}

// Criterion R3.
TEST_CASE("trace: the stop distance is measured along the normal on a slanted approach") {
    checkHit(flatMap(), {-512.0f, 0.0f, 100.0f}, {-412.0f, 0.0f, 0.0f}, kPlayerMins, kPlayerMaxs,
             {-436.0f - kStop, 0.0f, 24.0f + kStop}, {0.0f, 0.0f, 1.0f}, kFloor);
}

// Criterion R4.
TEST_CASE("trace: a box nearer than the stop distance stays where it is and can slide") {
    const MapData map = flatMap();

    const glm::vec3 near(-512.0f, 0.0f, 24.01f);
    const Trace into = traceBox(map, near, {-512.0f, 0.0f, 0.0f}, kPlayerMins, kPlayerMaxs);
    INFO("got: ", text(into));
    CHECK(into.fraction == 0.0f);
    CHECK(into.end == near);
    CHECK(glm::distance(into.normal, glm::vec3(0.0f, 0.0f, 1.0f)) <= 0.001f);
    CHECK(into.brush == kFloor);
    CHECK_FALSE(into.startSolid);

    // A box that only touches the floor is not inside it.
    const glm::vec3 to(-512.0f, 100.0f, 24.0f);
    checkExact(map, {-512.0f, 0.0f, 24.0f}, to, kPlayerMins, kPlayerMaxs, noHit(to));
}

// Criterion R5.
TEST_CASE("trace: the zone and a jump pad stop nothing") {
    const MapData map =
        parsed(world(box({-256.0f, -256.0f, -16.0f}, {256.0f, 256.0f, 0.0f}, "floor")) +
               entity("zone", "", box({-128.0f, -64.0f, 0.0f}, {0.0f, 64.0f, 128.0f}, "zone")) +
               entity("trigger_push", "\"target\" \"up\"\n",
                      box({64.0f, -64.0f, 0.0f}, {192.0f, 64.0f, 8.0f}, "pad")) +
               entity("target_position", "\"origin\" \"128 0 200\"\n\"targetname\" \"up\"\n", ""));
    REQUIRE(map.zone.has_value());
    REQUIRE(map.pushTriggers.size() == 1);

    for (const float x : {-64.0f, 128.0f}) {
        CAPTURE(x);
        checkHit(map, {x, 0.0f, 200.0f}, {x, 0.0f, -8.0f}, kRay, kRay, {x, 0.0f, kStop},
                 {0.0f, 0.0f, 1.0f}, 0);
    }
}

// Criterion R7. The two boxes share the face X 0. Each file order puts another box at index 0.
TEST_CASE("trace: the lowest brush index wins between equal brushes") {
    const std::string west = box({-64.0f, -64.0f, 0.0f}, {0.0f, 64.0f, 64.0f});
    const std::string east = box({0.0f, -64.0f, 0.0f}, {64.0f, 64.0f, 64.0f});
    for (const std::string &brushes : {west + east, east + west}) {
        const MapData map = parsed(world(brushes));
        REQUIRE(map.brushes.size() == 2);
        CAPTURE(vec(map.brushes[0].mins));

        const glm::vec3 inside(0.0f, 0.0f, 32.0f);
        const glm::vec3 above(0.0f, 0.0f, 200.0f);
        checkExact(map, inside, above, kPlayerMins, kPlayerMaxs, startInside(inside, 0));
        checkHit(map, above, inside, kPlayerMins, kPlayerMaxs, {0.0f, 0.0f, 88.0f + kStop},
                 {0.0f, 0.0f, 1.0f}, 0);
    }
}

// Criterion R8.
TEST_CASE("trace: a map with no brush and a trace far outside the map") {
    const glm::vec3 to(300.0f, -200.0f, 100.0f);
    const MapData empty = parsed(world(""));
    checkExact(empty, {-300.0f, 200.0f, 50.0f}, to, kPlayerMins, kPlayerMaxs, noHit(to));
    checkExact(empty, to, to, kRay, kRay, noHit(to));

    const MapData map = flatMap();
    struct Row {
        const char *name;
        glm::vec3 from;
        glm::vec3 to;
        int brush;
    };
    const std::vector<Row> rows = {
        {"through the map", {-100000.0f, 3.0f, 200.0f}, {100000.0f, 3.0f, 200.0f}, kWestWall},
        {"out of the map", {0.0f, 0.0f, 200.0f}, {100000.0f, 0.0f, 200.0f}, kEastWall},
        {"beside the map", {-100000.0f, 5000.0f, 200.0f}, {100000.0f, 5000.0f, 200.0f}, -1},
        {"far above the map",
         {-100000.0f, -100000.0f, 100000.0f},
         {100000.0f, 100000.0f, 100000.0f},
         -1},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const Trace grid = traceBox(map, row.from, row.to, kPlayerMins, kPlayerMaxs);
        const Trace all = traceBoxBruteForce(map, row.from, row.to, kPlayerMins, kPlayerMaxs);
        INFO("grid: ", text(grid));
        INFO("every brush: ", text(all));
        CHECK(isSame(grid, all));
        CHECK(grid.brush == row.brush);
        if (row.brush < 0) {
            CHECK(isSame(grid, noHit(row.to)));
        }
    }
}
