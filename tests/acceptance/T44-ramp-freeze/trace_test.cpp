#include <doctest/doctest.h>

#include "ramps.h"

#include <string>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace ramps;

namespace {

constexpr glm::vec3 kRay(0.0f);
constexpr glm::vec3 kNoNormal(0.0f);
constexpr float kReach = 10.0f; // the length of a move into the plane or away from it
constexpr float kNormalTolerance = 0.001f;

bool isSame(const Trace &a, const Trace &b) {
    return a.fraction == b.fraction && a.end == b.end && a.normal == b.normal &&
           a.brush == b.brush && a.startSolid == b.startSolid;
}

} // namespace

// Criterion A2 and the worry "the touch rule hides a real start inside a brush". Each plane is
// found by a fall onto it. The rows of a plane are the moves from the touch start `S` and from the
// deep start `D` (PLAN 7, the trace table).
TEST_CASE("touch: a box just behind a plane touches the brush and a deeper box is inside it") {
    const MapData ramp = rampMap();
    const MapData flat = flatMap();

    struct PlaneRow {
        std::string name;
        const MapData *map;
        float x;
        glm::vec3 mins;
        glm::vec3 maxs;
        bool isSlope;
    };
    const std::vector<PlaneRow> planes = {
        {"slope of ramp.map, player box", &ramp, kRampMiddleX, kPlayerMins, kPlayerMaxs, true},
        {"floor of flat.map, player box", &flat, 0.0f, kPlayerMins, kPlayerMaxs, false},
        {"floor of flat.map, ray", &flat, 0.0f, kRay, kRay, false},
    };
    for (const PlaneRow &plane : planes) {
        CAPTURE(plane.name);
        const Contact contact = touchBelow(*plane.map, plane.x, 0.0f, plane.mins, plane.maxs);
        const glm::vec3 n = contact.normal;
        REQUIRE((n.x < 0.0f) == plane.isSlope); // the ramp rises toward +X
        const glm::vec3 touch = touchStart(contact);
        const glm::vec3 deep = deepStart(contact);

        struct MoveRow {
            std::string name;
            glm::vec3 from;
            glm::vec3 to;
            Trace expected;
        };
        const Trace hit{.fraction = 0.0f, .end = touch, .normal = n, .brush = contact.brush};
        const Trace away{.fraction = 1.0f, .end = touch + (n * kReach)};
        const Trace still{.fraction = 1.0f, .end = touch};
        const Trace inside{
            .fraction = 0.0f, .end = deep, .brush = contact.brush, .startSolid = true};
        const std::vector<MoveRow> moves = {
            {"S, into the brush", touch, touch - (n * kReach), hit},
            {"S, away from the brush", touch, away.end, away},
            {"S, zero length", touch, touch, still},
            {"D, away from the brush", deep, deep + (n * kReach), inside},
            {"D, zero length", deep, deep, inside},
        };
        for (const MoveRow &move : moves) {
            CAPTURE(move.name);
            const Trace grid = traceBox(*plane.map, move.from, move.to, plane.mins, plane.maxs);
            const Trace brute =
                traceBoxBruteForce(*plane.map, move.from, move.to, plane.mins, plane.maxs);
            INFO("expected: " << text(move.expected));
            INFO("traceBox: " << text(grid));
            INFO("traceBoxBruteForce: " << text(brute));

            CHECK(isSame(brute, grid));
            CHECK(grid.fraction == move.expected.fraction);
            CHECK(grid.end == move.expected.end);
            const bool hasNormal = move.expected.normal == kNoNormal
                                       ? grid.normal == kNoNormal
                                       : glm::distance(grid.normal, n) <= kNormalTolerance;
            CHECK(hasNormal);
            CHECK(grid.brush == move.expected.brush);
            CHECK(grid.startSolid == move.expected.startSolid);
        }
    }
}

// Criterion R1 and the worry "the touch rule reaches player boxes" (PLAN 7 "for brushes only").
// The box of slot 0 overlaps the box of slot 5 on X by half of the touch depth. Players that
// overlap do not block, so the move of slot 0 toward slot 5 is the move with no player.
TEST_CASE("touch: a player box that overlaps the moving box by half of the touch depth does not "
          "block") {
    const MapData map = flatMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());

    const float width = kPlayerMaxs.x - kPlayerMins.x;
    const glm::vec3 from(0.0f, 0.0f, -kPlayerMins.z);
    const glm::vec3 to = from + glm::vec3(kReach, 0.0f, 0.0f);
    placeOnGround(world, kMover, from);
    placeOnGround(world, kEnemy,
                  from + glm::vec3(width - (kTouchStartDepth * kTraceTouchDepth), 0.0f, 0.0f));
    REQUIRE(overlap(playerOf(world, kMover), playerOf(world, kEnemy)));

    const MoveTrace move =
        traceMove(map, world.state(), kMover, from, to, kPlayerMins, kPlayerMaxs);
    const Trace alone = traceBox(map, from, to, kPlayerMins, kPlayerMaxs);
    INFO("traceMove: " << text(move.trace));
    INFO("traceBox: " << text(alone));
    CHECK(move.player == kNone);
    CHECK(move.trace.fraction == 1.0f);
    CHECK(isSame(move.trace, alone));
}
