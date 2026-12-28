#include <doctest/doctest.h>

#include "bots/nav_graph.h"
#include "bots/path_follower.h"
#include "map/map.h"
#include "sim/world.h"
#include "support/neutral_config.h"

#include "follow.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <vector>

using namespace p341;
using namespace follow;

namespace {

const int kSlot = 0;
const float kBlockHeight = 40.0f;  // plan.md, R1: a jump, as a crate of PLAN 7
const float kLedgeHeight = 200.0f; // plan.md, R2: a drop

} // namespace

// Criterion R1 (PLAN 9, PLAN 6 step 3) and the worry "the jump or drop fixture has a walk route".
// The block is 40 high, so only a jump link leads onto it.
TEST_CASE("links: the follower jumps onto a block 40 high and presses jump only for the jump "
          "link") {
    const MapData map = stepMap(kBlockHeight);
    const NavGraph graph = buildNavGraph(map);
    const int start = nav::nodeAt(graph, -64.0f, 0.0f, 0.0f);
    const int goal = nav::nodeAt(graph, 64.0f, 0.0f, kBlockHeight);
    REQUIRE(start >= 0);
    REQUIRE(goal >= 0);
    const NavPath route = nav::pathBetween(graph, start, goal);
    REQUIRE(countLinks(graph, route, NavLinkKind::Jump) == 1);
    REQUIRE_FALSE(isReachableWithout(graph, start, goal, NavLinkKind::Jump));

    World world;
    startWorld(world, map, neutralMatchConfig());
    players::placeOnGround(world, kSlot, nav::originOf(graph, start));
    PathFollower follower;
    follower.reset(kSlot, -1);
    const Trip trip = travel(world, follower, graph, kSlot, goal, kFixtureLimitTicks, &route);
    checkArrival(trip);
    CHECK(trip.jumpEvents >= 1);
}

// Criterion R2 (PLAN 9). The ledge is 200 high, so only a drop link leaves it.
TEST_CASE("links: the follower drops from a ledge 200 high and reaches a goal on the floor with "
          "no stuck event") {
    const MapData map = stepMap(kLedgeHeight);
    const NavGraph graph = buildNavGraph(map);
    const int start = nav::nodeAt(graph, 64.0f, 0.0f, kLedgeHeight);
    const int goal = nav::nodeAt(graph, -64.0f, 0.0f, 0.0f);
    REQUIRE(start >= 0);
    REQUIRE(goal >= 0);
    const NavPath route = nav::pathBetween(graph, start, goal);
    REQUIRE(countLinks(graph, route, NavLinkKind::Drop) == 1);
    REQUIRE_FALSE(isReachableWithout(graph, start, goal, NavLinkKind::Drop));

    World world;
    startWorld(world, map, neutralMatchConfig());
    players::placeOnGround(world, kSlot, nav::originOf(graph, start));
    PathFollower follower;
    follower.reset(kSlot, -1);
    const Trip trip = travel(world, follower, graph, kSlot, goal, kFixtureLimitTicks, &route);
    checkArrival(trip);
    CHECK(trip.jumpEvents == 0); // the route has no jump link
    CHECK(follower.stuckEvents() == 0);
}

// Criterion R3 (PLAN 7, PLAN 9) and the worries "the pad test passes while the follower steers in
// the flight" and "the shelf is reached with no JumpPad event". The goal is the shelf node nearest
// to the centre of the shelf, and the jump pad is the only way onto the north shelf.
TEST_CASE("links: the follower takes the jump pad of arena01 onto the north shelf and gives no "
          "command in the flight") {
    const MapData &map = nav::arena();
    const NavGraph &graph = nav::arenaGraph();
    const int start = nav::spawnNode(map, graph, 0, 0);
    const std::vector<int> shelf = nav::nodesOn(map, graph, nav::brushWith(map, nav::kNorthShelf));
    REQUIRE_FALSE(shelf.empty());
    const glm::vec3 centre((nav::kNorthShelf.mins + nav::kNorthShelf.maxs) * 0.5f);
    const int goal = *std::min_element(shelf.begin(), shelf.end(), [&](int a, int b) {
        return glm::distance(flat(nav::originOf(graph, a)), flat(centre)) <
               glm::distance(flat(nav::originOf(graph, b)), flat(centre));
    });
    const NavPath route = nav::pathBetween(graph, start, goal);
    REQUIRE(countLinks(graph, route, NavLinkKind::JumpPad) == 1);
    REQUIRE_FALSE(isReachableWithout(graph, start, goal, NavLinkKind::JumpPad));

    World world;
    startWorld(world, map, neutralMatchConfig());
    PathFollower follower;
    follower.reset(kSlot, -1);
    const Trip trip = travel(world, follower, graph, kSlot, goal, kArenaLimitTicks, &route);
    checkArrival(trip);
    CHECK(trip.padEvents == 1);
    CHECK(trip.flightCalls > 0);
}
