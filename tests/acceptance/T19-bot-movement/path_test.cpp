#include <doctest/doctest.h>

#include "bots/nav_graph.h"
#include "bots/path_follower.h"
#include "map/map.h"
#include "sim/limits.h"
#include "sim/match_config.h"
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
// The call of the run that gets the second destination, long before the first goal is reached.
const int kSwitchCall = 400;

} // namespace

// Criterion R5 (PLAN 9, ADR 6.8, decision 133): the path rules on every call of one run, and a new
// destination. The test does the search of the follower itself, on the two calls that search.
TEST_CASE("path: the path is the end of the searched path on every call and loses only its "
          "first element and follows a new destination") {
    const MapData &map = nav::arena();
    const NavGraph &graph = nav::arenaGraph();
    World world;
    startWorld(world, map, neutralMatchConfig());
    const int first = nav::laneNode(map, graph, 0);
    const int second = nav::laneNode(map, graph, 1);
    REQUIRE(first != second);

    PathFollower follower;
    CHECK(follower.path().empty()); // before the first step
    follower.reset(kSlot, -1);
    CHECK(follower.path().empty());
    CHECK(follower.stuckEvents() == 0);

    nav::Faults faults;
    std::vector<glm::vec3> searched; // the node origins of the last search
    std::vector<glm::vec3> last;     // the path after the call before
    int goal = first;
    bool isAtSecond = false;
    int call = 0;
    for (; call < kSwitchCall + kArenaLimitTicks && !isAtSecond; ++call) {
        const PlayerState &player = playerOf(world, kSlot);
        const bool searches = call == 0 || call == kSwitchCall;
        if (call == kSwitchCall) {
            REQUIRE_FALSE(hasReached(player, nav::originOf(graph, first)));
            goal = second;
        }
        const glm::vec3 target = nav::originOf(graph, goal);
        if (searches) {
            const int from = nearestNavNode(graph, player.origin);
            searched = originsOf(graph, nav::pathBetween(graph, from, goal));
        }
        const bool isAtGoal = hasReached(player, target);
        isAtSecond = isAtGoal && goal == second;

        const UserCmd cmd = follower.step(world, graph, target, yawOf(call));
        const std::vector<glm::vec3> path = pathOf(follower);
        const std::string at = "call " + std::to_string(call) + ": ";
        if (isAtGoal) {
            if (!path.empty()) {
                faults.add(at + "the path is not empty on the goal node");
            }
        } else if (path.empty()) {
            faults.add(at + "the path is empty");
        } else {
            if (path.back() != target) {
                faults.add(at + "the path does not end on the goal node");
            }
            if (!isSuffix(path, searched)) {
                faults.add(at + "the path is not the end of the searched path");
            }
            if (!searches && !isSuffix(path, last)) {
                faults.add(at + "the path changed by more than the loss of its first element");
            }
        }
        if (follower.stuckEvents() != 0) {
            faults.add(at + "a stuck event");
        }
        last = path;
        players::advance(world, kSlot, cmd);
    }
    CAPTURE(call);
    CHECK(isAtSecond);
    CHECK_MESSAGE(faults.count == 0, faults.report());

    // reset empties the path, and the next step searches again.
    const glm::vec3 back = nav::originOf(graph, first);
    static_cast<void>(follower.step(world, graph, back, 0.0f));
    REQUIRE_FALSE(follower.path().empty());
    follower.reset(kSlot, -1);
    CHECK(follower.path().empty());
    CHECK(follower.stuckEvents() == 0);
    static_cast<void>(follower.step(world, graph, back, 0.0f));
    CHECK_FALSE(follower.path().empty());
}

// Criterion R5, the refusals, and the worry "a reach test passes on an empty path": each row gives
// no command, an empty path and no stuck event on every one of 2 * kStuckWindowTicks calls. Two
// players on each team, so the round goes on when one of them is dead.
TEST_CASE("path: a refusal gives no command and an empty path and no stuck event (table: 7 "
          "rows)") {
    const MapData &map = nav::arena();
    const NavGraph &graph = nav::arenaGraph();
    const NavGraph empty;
    MatchConfig config = neutralMatchConfig();
    config.teamSize = 2;
    const int floorNode = nav::laneNode(map, graph, 0);
    const std::vector<int> block =
        nav::nodesOn(map, graph, nav::brushWith(map, nav::kWestBoostBlock));
    REQUIRE_FALSE(block.empty());

    struct Row {
        std::string name;
        int slot;
        bool hasReset;
        const NavGraph *graph;
        int goal;
        bool isDead;
    };
    const std::vector<Row> rows = {
        {"a goal on a boost block", kSlot, true, &graph, block.front(), false},
        {"an empty NavGraph", kSlot, true, &empty, floorNode, false},
        {"a follower with no reset", kSlot, false, &graph, floorNode, false},
        {"a slot of 10", kMaxPlayers, true, &graph, floorNode, false},
        {"a slot of -1", -1, true, &graph, floorNode, false},
        {"an inactive slot", 2, true, &graph, floorNode, false},
        {"a dead player", kSlot, true, &graph, floorNode, true},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World world;
        startWorld(world, map, config);
        if (row.isDead) {
            players::kill(world, row.slot);
        }
        PathFollower follower;
        if (row.hasReset) {
            follower.reset(row.slot, -1);
        }
        const glm::vec3 target = nav::originOf(graph, row.goal);
        int commands = 0;
        int paths = 0;
        for (int call = 0; call < kIdleCalls; ++call) {
            const UserCmd cmd = stepAndTick(world, follower, *row.graph, row.slot, target, 0.0f);
            commands += isNoCommand(cmd) ? 0 : 1;
            paths += follower.path().empty() ? 0 : 1;
        }
        CHECK(commands == 0);
        CHECK(paths == 0);
        CHECK(follower.stuckEvents() == 0);
        REQUIRE(world.state().phase == MatchPhase::Playing);
    }

    // The contrast: with a reset, a living player and a goal on the floor, the first call moves.
    World world;
    startWorld(world, map, config);
    PathFollower follower;
    follower.reset(kSlot, -1);
    const UserCmd cmd = follower.step(world, graph, nav::originOf(graph, floorNode), 0.0f);
    CHECK(moves(cmd));
    CHECK_FALSE(follower.path().empty());
}
