#include <doctest/doctest.h>

#include "bots/nav_graph.h"
#include "bots/path_follower.h"
#include "map/map.h"
#include "sim/match_config.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "follow.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <vector>

using namespace p341;
using namespace follow;

namespace {

const int kSlot = 0;
// A player that moves less than this in one tick has stopped.
const float kStopDistance = 0.01f;
const int kWindows = 6; // the windows of the case with no other route

// Drives the follower until its player stops, and returns that call, or -1.
int runUntilStop(World &world, PathFollower &follower, const NavGraph &graph, glm::vec3 target) {
    for (int call = 0; call < kFixtureLimitTicks; ++call) {
        const glm::vec3 from = playerOf(world, kSlot).origin;
        stepAndTick(world, follower, graph, kSlot, target, yawOf(call));
        if (glm::distance(playerOf(world, kSlot).origin, from) < kStopDistance) {
            return call;
        }
    }
    return -1;
}

} // namespace

// Criterion A3 (PLAN 9, owner answer 3) and the worries "the stuck test passes with 2 or more
// events or because the follower was never blocked", "the path counts as changed because a
// waypoint was reached", "the new path still passes the avoided node" and "the follower never
// reaches the goal after the event". The enemy of slot 5 stands on the node (160, 0) of the short
// corridor and gets no command.
TEST_CASE("stuck: a follower that an enemy blocks in the short corridor counts one stuck event "
          "and takes the long corridor and reaches the goal") {
    const MapData map = ringMap();
    const NavGraph graph = buildNavGraph(map);
    const int start = nav::nodeAt(graph, 0.0f, 0.0f, 0.0f);
    const int goal = nav::nodeAt(graph, 288.0f, 0.0f, 0.0f);
    const int enemyNode = nav::nodeAt(graph, 160.0f, 0.0f, 0.0f);
    const int longNode = nav::nodeAt(graph, 160.0f, 128.0f, 0.0f);
    REQUIRE(start >= 0);
    REQUIRE(goal >= 0);
    REQUIRE(enemyNode >= 0);
    REQUIRE(longNode >= 0);
    REQUIRE(nav::contains(nav::pathBetween(graph, start, goal).nodes, enemyNode));
    const glm::vec3 target = nav::originOf(graph, goal);

    World world;
    startWorld(world, map, neutralMatchConfig());
    const glm::vec3 enemyOrigin = playerOf(world, players::kEnemy).origin;
    REQUIRE(hasReached(playerOf(world, players::kEnemy), nav::originOf(graph, enemyNode)));
    REQUIRE(hasReached(playerOf(world, kSlot), nav::originOf(graph, start)));

    // The follower walks into the enemy and stops there, with no stuck event so far.
    PathFollower follower;
    follower.reset(kSlot, -1);
    const int stopCall = runUntilStop(world, follower, graph, target);
    REQUIRE(stopCall >= 0);
    REQUIRE(players::touchesAlongX(playerOf(world, kSlot), playerOf(world, players::kEnemy)));
    REQUIRE(follower.stuckEvents() == 0);

    // The event comes within two windows after the stop.
    std::vector<glm::vec3> old;
    for (int call = 0; call < 2 * kStuckWindowTicks && follower.stuckEvents() == 0; ++call) {
        old = pathOf(follower);
        stepAndTick(world, follower, graph, kSlot, target, yawOf(call));
    }
    REQUIRE(follower.stuckEvents() == 1);
    REQUIRE_FALSE(old.empty());

    // The new path: to the goal, past neither the first waypoint of the event nor the enemy, and
    // not what is left of the old path.
    const std::vector<glm::vec3> path = pathOf(follower);
    REQUIRE_FALSE(path.empty());
    CHECK(path.back() == target);
    CHECK_FALSE(holds(path, old.front()));
    CHECK_FALSE(holds(path, nav::originOf(graph, enemyNode)));
    CHECK_FALSE(isSuffix(path, old));
    CHECK(holds(path, nav::originOf(graph, longNode)));

    const Trip trip = travel(world, follower, graph, kSlot, goal, kFixtureLimitTicks);
    checkArrival(trip);
    CHECK(follower.stuckEvents() == 1);
    CHECK(playerOf(world, players::kEnemy).origin == enemyOrigin);
}

// Criterion R6 (PLAN 9, PLAN 6) and the worry "a stuck event is counted at the goal". The goal is
// the node (96, 0), west of the enemy.
TEST_CASE("stuck: a follower that stays on its goal counts no stuck event") {
    const MapData map = corridorMap();
    const NavGraph graph = buildNavGraph(map);
    const int goal = nav::nodeAt(graph, 96.0f, 0.0f, 0.0f);
    REQUIRE(goal >= 0);
    const glm::vec3 target = nav::originOf(graph, goal);
    World world;
    startWorld(world, map, neutralMatchConfig());

    PathFollower follower;
    follower.reset(kSlot, -1);
    checkArrival(travel(world, follower, graph, kSlot, goal, kFixtureLimitTicks));
    for (int call = 0; call < kIdleCalls; ++call) {
        stepAndTick(world, follower, graph, kSlot, target, yawOf(call));
    }
    CHECK(hasReached(playerOf(world, kSlot), target));
    CHECK(follower.stuckEvents() == 0);
}

// Criterion R6 and the worry "a stuck event is counted in Freeze". World::tick ignores movement in
// Freeze, so a follower that travels there would never move.
TEST_CASE("stuck: a follower in Freeze gives no command and counts no stuck event") {
    const MapData map = corridorMap();
    const NavGraph graph = buildNavGraph(map);
    const int goal = nav::nodeAt(graph, 96.0f, 0.0f, 0.0f);
    REQUIRE(goal >= 0);
    const glm::vec3 target = nav::originOf(graph, goal);
    MatchConfig config = neutralMatchConfig();
    config.freezeTicks = 300;
    REQUIRE(config.freezeTicks > kIdleCalls);
    World world;
    players::loadWorld(world, map, config);
    const glm::vec3 origin = playerOf(world, kSlot).origin;

    PathFollower follower;
    follower.reset(kSlot, -1);
    int commands = 0;
    for (int call = 0; call < kIdleCalls; ++call) {
        REQUIRE(world.state().phase == MatchPhase::Freeze);
        const UserCmd cmd = stepAndTick(world, follower, graph, kSlot, target, yawOf(call));
        commands += isNoCommand(cmd) ? 0 : 1;
    }
    CHECK(commands == 0);
    CHECK(follower.stuckEvents() == 0);
    CHECK(playerOf(world, kSlot).origin == origin);

    // The freeze ends, and the follower travels with a new stuck window.
    checkArrival(travel(world, follower, graph, kSlot, goal, kFixtureLimitTicks));
    CHECK(world.state().phase == MatchPhase::Playing);
    CHECK(follower.stuckEvents() == 0);
}

// Criterion R6: the stuck rule counts each window of travel. The corridor has one row of nodes,
// so the search that avoids the first waypoint finds nothing and the follower keeps its path.
TEST_CASE("stuck: a follower with no other route counts one stuck event for each window and "
          "keeps its goal") {
    const MapData map = corridorMap();
    const NavGraph graph = buildNavGraph(map);
    const int goal = nav::nodeAt(graph, 288.0f, 0.0f, 0.0f);
    REQUIRE(goal >= 0);
    const glm::vec3 target = nav::originOf(graph, goal);
    World world;
    startWorld(world, map, neutralMatchConfig());

    PathFollower follower;
    follower.reset(kSlot, -1);
    REQUIRE(runUntilStop(world, follower, graph, target) >= 0);
    REQUIRE(players::touchesAlongX(playerOf(world, kSlot), playerOf(world, players::kEnemy)));

    std::vector<int> eventCalls;
    int lostGoals = 0;
    for (int call = 0; call < kWindows * kStuckWindowTicks; ++call) {
        const int before = follower.stuckEvents();
        stepAndTick(world, follower, graph, kSlot, target, yawOf(call));
        if (follower.stuckEvents() != before) {
            REQUIRE(follower.stuckEvents() == before + 1);
            eventCalls.push_back(call);
        }
        const std::vector<glm::vec3> path = pathOf(follower);
        lostGoals += !path.empty() && path.back() == target ? 0 : 1;
    }
    REQUIRE(eventCalls.size() >= 3);
    for (std::size_t event = 1; event < eventCalls.size(); ++event) {
        CAPTURE(event);
        CHECK(eventCalls[event] - eventCalls[event - 1] == kStuckWindowTicks);
    }
    CHECK(lostGoals == 0);
    CHECK(players::touchesAlongX(playerOf(world, kSlot), playerOf(world, players::kEnemy)));
}
