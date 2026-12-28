#include <doctest/doctest.h>

#include "bots/nav_graph.h"
#include "bots/path_follower.h"
#include "map/map.h"
#include "sim/user_cmd.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "follow.h"

#include <glm/glm.hpp>

#include <string>
#include <vector>

using namespace p341;
using namespace follow;

namespace {

const int kSlot = 0;
// A waypoint nearer than this gives no steady direction to compare with.
const float kSteerDistance = 1.0f;

} // namespace

// Criterion R4 (ADR 6.8, decision 136) and the worry "the command sets walk or fire or a view
// pitch". The yaw differs on every call, and with no teammate the wish is the direction to the
// first waypoint, so a follower that ignores the yaw fails on its second call.
TEST_CASE("command: every command of a run on arena01 keeps the command rules and steers to the "
          "first waypoint") {
    const MapData &map = nav::arena();
    const NavGraph &graph = nav::arenaGraph();
    World world;
    startWorld(world, map, neutralMatchConfig());
    const int start = nav::spawnNode(map, graph, 0, 0);
    const int goal = nav::nearestZoneNode(map, graph, navTravelTimes(graph, start));
    const glm::vec3 target = nav::originOf(graph, goal);

    PathFollower follower;
    follower.reset(kSlot, -1);
    nav::Faults faults;
    int moving = 0;
    int steered = 0;
    int call = 0;
    for (; call < kArenaLimitTicks && !hasReached(playerOf(world, kSlot), target); ++call) {
        const PlayerState before = playerOf(world, kSlot);
        const std::vector<glm::vec3> pathBefore = pathOf(follower);
        const float yaw = yawOf(call);
        const UserCmd cmd = stepAndTick(world, follower, graph, kSlot, target, yaw);
        const std::string at = "call " + std::to_string(call) + ": ";
        if (const std::string broken = commandFault(cmd, yaw); !broken.empty()) {
            faults.add(at + broken);
        }
        if ((cmd.buttons & kButtonWalk) != 0) {
            faults.add(at + "walk is set");
        }
        if (!moves(cmd)) {
            continue;
        }
        ++moving;
        // Compare on a call that kept its first waypoint: the rules do not say whether a waypoint
        // that the player reaches on this call still steers it.
        const std::vector<glm::vec3> path = pathOf(follower);
        if (path.empty() || pathBefore.empty() || path.front() != pathBefore.front()) {
            continue;
        }
        const glm::vec2 toWaypoint = flat(path.front() - before.origin);
        if (glm::length(toWaypoint) <= kSteerDistance) {
            continue;
        }
        ++steered;
        if (!isSameDirection(wishDirection(cmd), unit(toWaypoint))) {
            faults.add(at + "the wish is " + text(wishDirection(cmd)) +
                       " and the first waypoint is at " + text(unit(toWaypoint)));
        }
    }
    CAPTURE(call);
    CHECK(hasReached(playerOf(world, kSlot), target));
    CHECK_MESSAGE(faults.count == 0, faults.report());
    CHECK(moving > 0);
    CHECK(steered > moving / 2); // most calls keep their first waypoint
}

// Criterion R4 and the worry "the wish is compared with one yaw only". The player stands beside
// its spawn node, so the direction to the first waypoint lies on no axis.
TEST_CASE("command: the wish direction of one state is the same for four values of yaw (table: "
          "4 rows)") {
    const MapData &map = nav::arena();
    const NavGraph &graph = nav::arenaGraph();
    World world;
    startWorld(world, map, neutralMatchConfig());
    const int start = nav::spawnNode(map, graph, 0, 0);
    const int goal = nav::nearestZoneNode(map, graph, navTravelTimes(graph, start));
    const glm::vec3 origin = nav::originOf(graph, start) + glm::vec3(5.0f, 9.0f, 0.0f);
    players::placeOnGround(world, kSlot, origin);

    const std::vector<float> yaws = {0.0f, 90.0f, -135.0f, 47.5f};
    std::vector<UserCmd> cmds;
    for (const float yaw : yaws) {
        CAPTURE(yaw);
        PathFollower follower;
        follower.reset(kSlot, -1);
        const UserCmd cmd = follower.step(world, graph, nav::originOf(graph, goal), yaw);
        REQUIRE(moves(cmd));
        CHECK(commandFault(cmd, yaw) == "");
        REQUIRE_FALSE(follower.path().empty());
        const glm::vec2 toWaypoint = unit(flat(follower.path().front() - origin));
        CAPTURE(text(wishDirection(cmd)));
        CAPTURE(text(toWaypoint));
        CHECK(isSameDirection(wishDirection(cmd), toWaypoint));
        cmds.push_back(cmd);
    }
    for (std::size_t row = 1; row < cmds.size(); ++row) {
        CAPTURE(yaws[row]);
        CHECK(isSameDirection(wishDirection(cmds[row]), wishDirection(cmds[0])));
        // The same wish under another yaw needs other values of forward and right.
        CHECK((cmds[row].forward != cmds[0].forward || cmds[row].right != cmds[0].right));
    }
}
