#include <doctest/doctest.h>

#include "bots/nav_graph.h"
#include "bots/path_follower.h"
#include "map/map.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "acceptance/T19-bot-movement/follow.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

using namespace p341;
using namespace follow;

// The rules of the path follower that no acceptance test of T19 covers on its own. Without one of
// them, the `slow` case of T19 counts too many stuck events, but it does not say why.

namespace {

const int kSlot = 0;
const float kSpeedTolerance = 0.1f; // units per second

const glm::vec2 kEast(1.0f, 0.0f);
const glm::vec2 kNorth(0.0f, 1.0f);
const glm::vec2 kSouth(0.0f, -1.0f);

// The ring of T19 with a block 40 high in the short corridor. Side 1 starts in the long corridor.
MapData blockRingMap() {
    return nav::roomMap({-16.0f, -16.0f, 0.0f}, {304.0f, 144.0f, 128.0f},
                        movement::box({16.0f, 16.0f, 0.0f}, {272.0f, 112.0f, 128.0f}, "wall") +
                            movement::box({144.0f, -16.0f, 0.0f}, {208.0f, 16.0f, 40.0f}),
                        movement::spawn({0.0f, 0.0f, 24.0f}, 0.0f, 0) +
                            movement::spawn({288.0f, 128.0f, 24.0f}, 180.0f, 1));
}

// The yard of T19 with a bridge along X over the row Y 0. A player fits under it and on it.
const float kBridgeTop = 116.0f;
MapData bridgeMap() {
    return nav::roomMap({-240.0f, -176.0f, 0.0f}, {240.0f, 176.0f, 256.0f},
                        movement::box({-240.0f, -48.0f, 100.0f}, {240.0f, 48.0f, kBridgeTop}),
                        movement::spawn({-224.0f, -160.0f, 24.0f}, 0.0f, 0) +
                            movement::spawn({-224.0f, 160.0f, 24.0f}, 0.0f, 0) +
                            movement::spawn({224.0f, -160.0f, 24.0f}, 180.0f, 1) +
                            movement::spawn({224.0f, 160.0f, 24.0f}, 180.0f, 1));
}

// A wall from X -112 to 0 with its south side at Y 16, so the way from the west end of the room to
// its north end bends around the corner (0, 16).
MapData cornerMap() {
    return nav::roomMap({-112.0f, -112.0f, 0.0f}, {112.0f, 112.0f, 128.0f},
                        movement::box({-112.0f, 16.0f, 0.0f}, {0.0f, 112.0f, 128.0f}, "wall"),
                        movement::spawn({-96.0f, -96.0f, 24.0f}, 0.0f, 0) +
                            movement::spawn({0.0f, -96.0f, 24.0f}, 0.0f, 0) +
                            movement::spawn({96.0f, -96.0f, 24.0f}, 180.0f, 1) +
                            movement::spawn({96.0f, 96.0f, 24.0f}, 180.0f, 1));
}

// The yard of T19 with a wall 1 thick between the rows Y 0 and Y 32. Its only gap is at the east
// end.
MapData thinWallMap() {
    return nav::roomMap({-240.0f, -176.0f, 0.0f}, {240.0f, 176.0f, 128.0f},
                        movement::box({-240.0f, 15.5f, 0.0f}, {112.0f, 16.5f, 128.0f}, "wall"),
                        movement::spawn({-224.0f, -160.0f, 24.0f}, 0.0f, 0) +
                            movement::spawn({-224.0f, 160.0f, 24.0f}, 0.0f, 0) +
                            movement::spawn({224.0f, -160.0f, 24.0f}, 180.0f, 1) +
                            movement::spawn({224.0f, 160.0f, 24.0f}, 180.0f, 1));
}

MatchConfig twoOnEachTeam() {
    MatchConfig config = neutralMatchConfig();
    config.teamSize = 2;
    return config;
}

glm::vec3 nodeOrigin(const NavGraph &graph, glm::vec2 at, float floor) {
    const int node = nav::nodeAt(graph, at.x, at.y, floor);
    REQUIRE(node >= 0);
    return nav::originOf(graph, node);
}

} // namespace

// Decision 354. The ledge is 200 high and has no way up, so the search on the landing finds no
// path.
TEST_CASE("path follower: a player that lands away from its path searches again") {
    const float ledge = 200.0f;
    const MapData map = stepMap(ledge);
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 goal = nodeOrigin(graph, {96.0f, 96.0f}, ledge);
    World world;
    startWorld(world, map, neutralMatchConfig());
    players::placeOnGround(world, kSlot, nodeOrigin(graph, {64.0f, -96.0f}, ledge));
    PathFollower follower;
    follower.reset(kSlot, -1);
    CHECK(moves(stepAndTick(world, follower, graph, kSlot, goal, 0.0f)));

    WorldState state = world.state();
    PlayerState &player = state.players[static_cast<std::size_t>(kSlot)];
    player.origin = nodeOrigin(graph, {-64.0f, 0.0f}, 0.0f) + glm::vec3(0.0f, 0.0f, 50.0f);
    player.velocity = glm::vec3(0.0f);
    player.grounded = false;
    world.restoreState(state);
    for (int call = 0; call < kTickRate && !playerOf(world, kSlot).grounded; ++call) {
        stepAndTick(world, follower, graph, kSlot, goal, 0.0f);
        CHECK_FALSE(follower.path().empty()); // no search in the air
    }
    REQUIRE(playerOf(world, kSlot).grounded);
    CHECK(isNoCommand(follower.step(world, graph, goal, 0.0f)));
    CHECK(follower.path().empty());
    CHECK(follower.stuckEvents() == 0);
}

// Decision 427. A bot strafes and slides between two calls of `step`. The test moves the player
// around the corner instead. The old first waypoint is then behind the wall.
TEST_CASE("path follower: a player that moved while it stood searches again") {
    const MapData map = cornerMap();
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 goal = nodeOrigin(graph, {96.0f, 64.0f}, 0.0f);
    World world;
    startWorld(world, map, twoOnEachTeam());
    players::placeOnGround(world, kSlot, nodeOrigin(graph, {-96.0f, -32.0f}, 0.0f));
    PathFollower follower;
    follower.reset(kSlot, -1);
    static_cast<void>(follower.step(world, graph, goal, 0.0f));
    REQUIRE_FALSE(follower.path().empty());
    REQUIRE(follower.path().front().x < 0.0f);

    const glm::vec3 behindCorner = nodeOrigin(graph, {32.0f, 64.0f}, 0.0f);
    players::placeOnGround(world, kSlot, behindCorner);
    static_cast<void>(follower.stand(world, graph, 0.0f));
    static_cast<void>(follower.step(world, graph, goal, 0.0f));
    REQUIRE_FALSE(follower.path().empty());
    CHECK(follower.path().front().x > behindCorner.x);
    for (const glm::vec3 waypoint : follower.path()) {
        CHECK(waypoint.y > 0.0f); // the way leads straight to the goal and not around the corner
    }
}

// Decision 361. The ledge starts at X 16, and the drop is 200 deep.
TEST_CASE("path follower: a follower slows down before it drops from a ledge") {
    const float ledge = 200.0f;
    const MapData map = stepMap(ledge);
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 goal = nodeOrigin(graph, {-64.0f, 0.0f}, 0.0f);
    World world;
    startWorld(world, map, neutralMatchConfig());
    players::placeOnGround(world, kSlot, nodeOrigin(graph, {96.0f, 0.0f}, ledge));
    PathFollower follower;
    follower.reset(kSlot, -1);
    for (int call = 0; call < kTickRate && playerOf(world, kSlot).grounded; ++call) {
        stepAndTick(world, follower, graph, kSlot, goal, yawOf(call));
    }
    REQUIRE_FALSE(playerOf(world, kSlot).grounded);
    const float speed = glm::length(flat(playerOf(world, kSlot).velocity));
    CHECK(speed > 0.0f);
    // The walking speed and one tick of acceleration.
    const MoveTuning tuning;
    const float limit =
        tuning.maxSpeed * (tuning.walkSpeedFactor + tuning.groundAccel * kTickSeconds);
    CHECK(speed <= limit + kSpeedTolerance);
}

// Decision 361. The top of the north catwalk is 4 nodes wide. The goals lie on its two edges, so
// the path turns beside a drop on every trip.
TEST_CASE("path follower: a follower that turns at the edge of a catwalk does not fall") {
    const MapData &map = nav::arena();
    const NavGraph &graph = nav::arenaGraph();
    const float top = 192.0f; // PLAN 7
    const glm::vec3 start = nodeOrigin(graph, {-1088.0f, 1504.0f}, top);
    World world;
    startWorld(world, map, neutralMatchConfig());
    for (const float x : {-1024.0f, -960.0f, -896.0f, -832.0f, -768.0f}) {
        CAPTURE(x);
        const int goal = nav::nodeAt(graph, x, 1408.0f, top);
        REQUIRE(goal >= 0);
        players::placeOnGround(world, kSlot, start);
        PathFollower follower;
        follower.reset(kSlot, -1);
        // On along the edge, past the goal: the follower turns there.
        const glm::vec3 last = nodeOrigin(graph, {-448.0f, 1408.0f}, top);
        static_cast<void>(travel(world, follower, graph, kSlot, goal, kArenaLimitTicks));
        bool hasFallen = false;
        for (int call = 0;
             call < kArenaLimitTicks && !hasFallen && !hasReached(playerOf(world, kSlot), last);
             ++call) {
            stepAndTick(world, follower, graph, kSlot, last, yawOf(call));
            hasFallen = playerOf(world, kSlot).origin.z < top;
        }
        CHECK_FALSE(hasFallen);
    }
}

// Decision 355. The goal is where the pad throws the player, so its node comes right after the node
// on the pad. The player reaches that node before it touches the pad.
TEST_CASE(
    "path follower: a node on a jump pad stays on the path until the player touches the pad") {
    const MapData &map = nav::arena();
    const NavGraph &graph = nav::arenaGraph();
    const float shelfTop = nav::kNorthShelf.maxs.z;
    const int goal = nav::nodeAt(graph, 0.0f, 1184.0f, shelfTop);
    REQUIRE(goal >= 0);
    World world;
    startWorld(world, map, neutralMatchConfig());
    PathFollower follower;
    follower.reset(kSlot, -1);
    const Trip trip = travel(world, follower, graph, kSlot, goal, kArenaLimitTicks);
    checkArrival(trip);
    CHECK(trip.padEvents == 1);
    CHECK(follower.stuckEvents() == 0);
}

// Decision 356. Each of the two walks to the start of the other.
TEST_CASE("path follower: two followers of one team that meet head-on pass each other") {
    const MapData map = yardMap();
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 west = nodeOrigin(graph, {-192.0f, 0.0f}, 0.0f);
    const glm::vec3 east = nodeOrigin(graph, {192.0f, 0.0f}, 0.0f);
    World world;
    startWorld(world, map, twoOnEachTeam());
    players::placeOnGround(world, kSlot, west);
    players::placeOnGround(world, players::kTeammate, east);
    PathFollower eastward;
    PathFollower westward;
    eastward.reset(kSlot, -1);
    westward.reset(players::kTeammate, -1);
    bool hasPassed = false;
    int tick = 0;
    for (; tick < kFixtureLimitTicks && !hasPassed; ++tick) {
        players::Commands cmds{};
        cmds[static_cast<std::size_t>(kSlot)] = eastward.step(world, graph, east, 0.0f);
        cmds[static_cast<std::size_t>(players::kTeammate)] =
            westward.step(world, graph, west, 0.0f);
        world.tick(cmds);
        hasPassed = hasReached(playerOf(world, kSlot), east) ||
                    hasReached(playerOf(world, players::kTeammate), west);
    }
    CAPTURE(tick);
    CHECK(hasPassed);
    CHECK(eastward.stuckEvents() == 0);
    CHECK(westward.stuckEvents() == 0);
}

// Decision 357. The way there and back takes about a second, so without the rule a window can end
// near the place where it started.
TEST_CASE("path follower: an arrival ends the stuck window") {
    const MapData map = yardMap();
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 west = nodeOrigin(graph, {-64.0f, 0.0f}, 0.0f);
    const glm::vec3 east = nodeOrigin(graph, {64.0f, 0.0f}, 0.0f);
    World world;
    startWorld(world, map, neutralMatchConfig());
    players::placeOnGround(world, kSlot, west);
    PathFollower follower;
    follower.reset(kSlot, -1);
    glm::vec3 goal = east;
    int arrivals = 0;
    for (int call = 0; call < 2 * kFixtureLimitTicks; ++call) {
        if (hasReached(playerOf(world, kSlot), goal)) {
            ++arrivals;
            goal = goal == east ? west : east;
        }
        stepAndTick(world, follower, graph, kSlot, goal, yawOf(call));
    }
    CHECK(arrivals > 10);
    CHECK(follower.stuckEvents() == 0);
}

// Decision 582. Each way there and back takes one stuck window and ends before an arrival, so only
// the way between the two ends of the window shows that the follower is not blocked.
TEST_CASE("path follower: a follower that turns round is not stuck") {
    const MapData map = yardMap();
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 west = nodeOrigin(graph, {-192.0f, 0.0f}, 0.0f);
    const glm::vec3 east = nodeOrigin(graph, {192.0f, 0.0f}, 0.0f);
    World world;
    startWorld(world, map, neutralMatchConfig());
    const glm::vec3 start = nodeOrigin(graph, {0.0f, 0.0f}, 0.0f);
    players::placeOnGround(world, kSlot, start);
    PathFollower follower;
    follower.reset(kSlot, -1);
    int arrivals = 0;
    int returns = 0; // windows of the old rule that end near their start
    glm::vec3 windowStart = start;
    for (int call = 0; call < 10 * kStuckWindowTicks; ++call) {
        const glm::vec3 origin = playerOf(world, kSlot).origin;
        if (call % kStuckWindowTicks == 0) {
            returns += call > 0 && glm::distance(origin, windowStart) < kStuckDistance ? 1 : 0;
            windowStart = origin;
        }
        const glm::vec3 goal = call % kStuckWindowTicks < kStuckWindowTicks / 2 ? east : west;
        arrivals += hasReached(playerOf(world, kSlot), goal) ? 1 : 0;
        stepAndTick(world, follower, graph, kSlot, goal, 0.0f);
    }
    CHECK(arrivals == 0);
    CHECK(returns > 5);
    CHECK(follower.stuckEvents() == 0);
}

// Decision 582. A jump in place lifts the player more than kStuckDistance, and it is still stuck.
// The enemy stands on the edge of the block, so no jump gets up there.
TEST_CASE("path follower: a follower that jumps in place is stuck (table: 2 rows)") {
    const MapData map = blockRingMap();
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 nearGoal = nodeOrigin(graph, {256.0f, 0.0f}, 0.0f);
    const glm::vec3 farGoal = nodeOrigin(graph, {288.0f, 0.0f}, 0.0f);
    for (const bool movesGoal : {false, true}) {
        CAPTURE(movesGoal);
        World world;
        startWorld(world, map, neutralMatchConfig());
        players::placeOnGround(world, players::kEnemy, {150.0f, 0.0f, 64.0f});
        players::placeOnGround(
            world, kSlot, nodeOrigin(graph, {0.0f, 0.0f}, 0.0f) + glm::vec3(88.0f, 0.0f, 0.0f));
        PathFollower follower;
        follower.reset(kSlot, -1);
        int jumps = 0;
        for (int call = 0; call < 4 * kStuckWindowTicks && follower.stuckEvents() == 0; ++call) {
            const bool isNear = movesGoal && call % kStuckWindowTicks >= kStuckWindowTicks / 2;
            const UserCmd cmd =
                stepAndTick(world, follower, graph, kSlot, isNear ? nearGoal : farGoal, 0.0f);
            jumps += (cmd.buttons & kButtonJump) != 0 ? 1 : 0;
        }
        CHECK(jumps >= 1);
        CHECK(follower.stuckEvents() == 1);
    }
}

// Decision 582. The follower circles between a teammate that rests and an enemy that stands, in a
// space wider than kStuckDistance. Its destination does not move, so it is stuck and gets out.
TEST_CASE("path follower: a follower that circles in a small space is stuck") {
    const MapData map = movement::arenaMap();
    const NavGraph graph = buildNavGraph(map);
    const int goal = nav::nodeAt(graph, -1824.0f, 32.0f, 0.0f);
    REQUIRE(goal >= 0);
    World world;
    startWorld(world, map, twoOnEachTeam());
    players::placeOnGround(world, 1, nodeOrigin(graph, {-64.0f, -160.0f}, 0.0f));
    players::placeOnGround(world, players::kEnemy, nodeOrigin(graph, {0.0f, -192.0f}, 0.0f));
    players::placeOnGround(world, kSlot, nodeOrigin(graph, {352.0f, -32.0f}, 0.0f));
    PathFollower follower;
    follower.reset(kSlot, -1);
    checkArrival(travel(world, follower, graph, kSlot, goal, 30 * kTickRate));
    CHECK(follower.stuckEvents() >= 1);
}

// Decision 582. The test moves the player away and back inside one window, and the destination
// once. Both must be kStuckDistance, or the follower is stuck.
TEST_CASE("path follower: how far a turn must go to be no stuck event (table: 4 rows)") {
    struct Row {
        float walk;
        float goalMove;
        int events;
    };
    const Row rows[] = {
        {kStuckDistance, kStuckDistance, 0},
        {kStuckDistance - 1.0f, kStuckDistance, 1},
        {kStuckDistance, kStuckDistance - 1.0f, 1},
        {kStuckDistance, 0.0f, 1},
    };
    const MapData map = yardMap();
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 start = nodeOrigin(graph, {-128.0f, 0.0f}, 0.0f);
    const glm::vec3 goal = nodeOrigin(graph, {128.0f, 0.0f}, 0.0f);
    for (const Row &row : rows) {
        CAPTURE(row.walk);
        CAPTURE(row.goalMove);
        World world;
        startWorld(world, map, neutralMatchConfig());
        PathFollower follower;
        follower.reset(kSlot, -1);
        for (int call = 0; call <= kStuckWindowTicks; ++call) {
            const bool isAway = call == kStuckWindowTicks / 2;
            players::placeOnGround(world, kSlot,
                                   start + glm::vec3(isAway ? row.walk : 0.0f, 0.0f, 0.0f));
            const float move = call > kStuckWindowTicks / 2 ? row.goalMove : 0.0f;
            follower.step(world, graph, goal + glm::vec3(move, 0.0f, 0.0f), 0.0f);
        }
        CHECK(follower.stuckEvents() == row.events);

        // A turn excuses its own window only.
        for (int call = 0; call < kStuckWindowTicks; ++call) {
            players::placeOnGround(world, kSlot, start);
            follower.step(world, graph, goal + glm::vec3(row.goalMove, 0.0f, 0.0f), 0.0f);
        }
        CHECK(follower.stuckEvents() == row.events + 1);
    }
}

// Decision 361. At full speed the second waypoint counts too: the first one is too near to slow
// down in time. The goal is that second waypoint, at the edge of the ledge.
TEST_CASE("path follower: a fast follower slows down two waypoints before the edge") {
    const float ledge = 200.0f;
    const MapData map = stepMap(ledge);
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 start = nodeOrigin(graph, {96.0f, 0.0f}, ledge);
    const glm::vec3 goal = nodeOrigin(graph, {32.0f, 0.0f}, ledge);
    for (const bool isFast : {false, true}) {
        CAPTURE(isFast);
        World world;
        startWorld(world, map, neutralMatchConfig());
        put(world, kSlot, start, {isFast ? -MoveTuning{}.maxSpeed : 0.0f, 0.0f, 0.0f});
        PathFollower follower;
        follower.reset(kSlot, -1);
        const UserCmd cmd = follower.step(world, graph, goal, 0.0f);
        REQUIRE(follower.path().size() == 2);
        CHECK(moves(cmd) == !isFast);
    }
}

// Decision 361. Beside a drop a follower keeps its speed on a straight way, and in the air.
TEST_CASE("path follower: a fast follower slows down only on the ground and before a turn (table: "
          "3 rows)") {
    const float ledge = 200.0f;
    const MapData map = stepMap(ledge);
    const NavGraph graph = buildNavGraph(map);
    struct Row {
        const char *name;
        glm::vec2 goal;
        bool isGrounded;
        bool isMoving;
    };
    const std::vector<Row> rows = {
        {"the goal is near", {32.0f, 0.0f}, true, false},
        {"the goal is near, in the air", {32.0f, 0.0f}, false, true},
        {"straight on along the edge", {32.0f, 96.0f}, true, true},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World world;
        startWorld(world, map, neutralMatchConfig());
        const glm::vec3 start = nodeOrigin(graph, {32.0f, -64.0f}, ledge);
        put(world, kSlot, start, {0.0f, MoveTuning{}.maxSpeed, 0.0f});
        WorldState state = world.state();
        state.players[static_cast<std::size_t>(kSlot)].grounded = row.isGrounded;
        world.restoreState(state);
        PathFollower follower;
        follower.reset(kSlot, -1);
        CHECK(moves(follower.step(world, graph, nodeOrigin(graph, row.goal, ledge), 0.0f)) ==
              row.isMoving);
    }
}

// Decision 362. Each enemy stands where the nearest node of the blocked player is the node of its
// first waypoint, where the way around leads over a landing, or beside the goal.
TEST_CASE("path follower: a stuck follower keeps to the way around (table: 6 rows)") {
    struct Row {
        const char *name;
        bool hasBlock; // the enemy stands on the block
        float enemyX;
        float goalX;
    };
    const std::vector<Row> rows = {
        {"the first waypoint is the nearest node", false, 174.5f, 288.0f},
        {"the way around starts with a drop", true, 176.0f, 288.0f},
        {"the same from further on the block", true, 184.0f, 288.0f},
        {"the goal comes right after the first waypoint", false, 174.5f, 192.0f},
        {"the enemy stands on the first waypoint", false, 160.0f, 192.0f},
        {"the first waypoint is the goal", false, 176.0f, 192.0f},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const MapData map = row.hasBlock ? blockRingMap() : ringMap();
        const NavGraph graph = buildNavGraph(map);
        const int goal = nav::nodeAt(graph, row.goalX, 0.0f, 0.0f);
        REQUIRE(goal >= 0);
        World world;
        startWorld(world, map, neutralMatchConfig());
        const glm::vec3 enemy = nodeOrigin(graph, {160.0f, 0.0f}, row.hasBlock ? 40.0f : 0.0f);
        players::placeOnGround(world, players::kEnemy, {row.enemyX, 0.0f, enemy.z});
        PathFollower follower;
        follower.reset(kSlot, -1);
        // The follower rests on its start node first. The time of the blocked nodes must start with
        // the stuck event and not with the reset.
        for (int call = 0; call <= kBlockedNodesTicks; ++call) {
            static_cast<void>(
                follower.step(world, graph, nodeOrigin(graph, {0.0f, 0.0f}, 0.0f), 0.0f));
        }
        checkArrival(travel(world, follower, graph, kSlot, goal, 2 * kFixtureLimitTicks));
        CHECK(follower.stuckEvents() >= 1);
        CHECK(follower.stuckEvents() <= 2);
    }
}

// Decision 362. In an open room the enemy can cover two rows of nodes, so one blocked node is not
// enough, and a way around can start with the node that the enemy blocks.
TEST_CASE("path follower: a stuck follower gets around an enemy anywhere in an open room") {
    const float step = 8.0f;
    const MapData map = yardMap();
    const NavGraph graph = buildNavGraph(map);
    const int goal = nav::nodeAt(graph, 192.0f, 0.0f, 0.0f);
    REQUIRE(goal >= 0);
    const glm::vec3 start = nodeOrigin(graph, {-192.0f, 0.0f}, 0.0f);
    int stuckRuns = 0;
    const auto run = [&](float x, float y) {
        CAPTURE(x);
        CAPTURE(y);
        World world;
        startWorld(world, map, neutralMatchConfig());
        players::placeOnGround(world, kSlot, start);
        players::placeOnGround(world, players::kEnemy, {x, y, start.z});
        PathFollower follower;
        follower.reset(kSlot, -1);
        checkArrival(travel(world, follower, graph, kSlot, goal, kFixtureLimitTicks));
        CHECK(follower.stuckEvents() <= 2);
        stuckRuns += follower.stuckEvents() > 0 ? 1 : 0;
    };
    for (int column = 0; column <= 8; ++column) {
        for (int row = -4; row <= 4; ++row) {
            run(-64.0f + (step * static_cast<float>(column)), step * static_cast<float>(row));
        }
    }
    run(-49.5f, 0.0f); // the nearest node of the blocked player is its first waypoint
    CHECK(stuckRuns > 60);
}

// Decision 362. The enemy stands beside the goal, so the last waypoint is the blocked one. The goal
// is free from another side only.
TEST_CASE("path follower: a stuck follower comes to its goal from another side (table: 5 rows)") {
    const MapData map = yardMap();
    const NavGraph graph = buildNavGraph(map);
    const int goal = nav::nodeAt(graph, 192.0f, 0.0f, 0.0f);
    REQUIRE(goal >= 0);
    const glm::vec3 start = nodeOrigin(graph, {-192.0f, 0.0f}, 0.0f);
    const std::vector<glm::vec2> enemies = {
        {176.0f, 0.0f}, {180.0f, -20.0f}, {176.0f, -16.0f}, {176.0f, 16.0f}, {184.0f, 20.0f}};
    for (const glm::vec2 enemy : enemies) {
        CAPTURE(text(enemy));
        World world;
        startWorld(world, map, neutralMatchConfig());
        players::placeOnGround(world, kSlot, start);
        players::placeOnGround(world, players::kEnemy, {enemy.x, enemy.y, start.z});
        PathFollower follower;
        follower.reset(kSlot, -1);
        checkArrival(travel(world, follower, graph, kSlot, goal, 2 * kFixtureLimitTicks));
        CHECK(follower.stuckEvents() >= 1);
    }
}

// Decision 362. The player gets stuck once at the corner of a tower with two steps, with no enemy
// near. The way that is left ends in a fall each time, so it arrives only after the node is free
// again.
TEST_CASE("path follower: a blocked node is free again some time after the last stuck event") {
    const MapData map =
        nav::roomMap({-240.0f, -176.0f, 0.0f}, {240.0f, 176.0f, 256.0f},
                     movement::box({-80.0f, -80.0f, 0.0f}, {80.0f, 80.0f, 40.0f}) +
                         movement::box({-48.0f, -80.0f, 40.0f}, {80.0f, 80.0f, 80.0f}),
                     movement::spawn({-224.0f, -160.0f, 24.0f}, 0.0f, 0) +
                         movement::spawn({224.0f, 160.0f, 24.0f}, 180.0f, 1));
    const NavGraph graph = buildNavGraph(map);
    const int goal = nav::nodeAt(graph, -32.0f, -64.0f, 80.0f);
    REQUIRE(goal >= 0);
    World world;
    startWorld(world, map, neutralMatchConfig());
    players::placeOnGround(world, kSlot, nodeOrigin(graph, {96.0f, -128.0f}, 0.0f));
    PathFollower follower;
    follower.reset(kSlot, -1);
    checkArrival(travel(world, follower, graph, kSlot, goal, 3 * kBlockedNodesTicks));
    CHECK(follower.stuckEvents() == 1);
}

// Decision 362. The enemy blocks the short corridor of the ring once and then leaves it.
TEST_CASE("path follower: a blocked node is free again after the arrival and for a new destination "
          "(table: 2 rows)") {
    const MapData map = ringMap();
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 blockedNode = nodeOrigin(graph, {160.0f, 0.0f}, 0.0f);
    const int goal = nav::nodeAt(graph, 288.0f, 0.0f, 0.0f);
    REQUIRE(goal >= 0);
    for (const bool hasArrived : {true, false}) {
        CAPTURE(hasArrived);
        World world;
        startWorld(world, map, neutralMatchConfig());
        players::placeOnGround(world, players::kEnemy, blockedNode);
        PathFollower follower;
        follower.reset(kSlot, -1);
        glm::vec3 destination = nav::originOf(graph, goal);
        if (hasArrived) {
            checkArrival(travel(world, follower, graph, kSlot, goal, kFixtureLimitTicks));
        } else {
            for (int call = 0; call < kFixtureLimitTicks && follower.stuckEvents() == 0; ++call) {
                stepAndTick(world, follower, graph, kSlot, destination, 0.0f);
            }
            destination = nodeOrigin(graph, {256.0f, 0.0f}, 0.0f);
        }
        REQUIRE(follower.stuckEvents() == 1);
        REQUIRE_FALSE(holds(pathOf(follower), blockedNode));

        players::placeOnGround(world, players::kEnemy, nodeOrigin(graph, {160.0f, 128.0f}, 0.0f));
        players::placeOnGround(world, kSlot, nodeOrigin(graph, {0.0f, 0.0f}, 0.0f));
        static_cast<void>(follower.step(world, graph, destination, 0.0f));
        CHECK(holds(pathOf(follower), blockedNode));
    }
}

// Decision 362. Two enemies block both corridors of the ring. The follower then forgets the blocked
// nodes, so it finds the short corridor again after the enemy there is gone. It stands in the long
// one at that time, and its enemy stays.
TEST_CASE("path follower: a follower with no way left forgets the blocked nodes") {
    const MapData map =
        nav::roomMap({-16.0f, -16.0f, 0.0f}, {304.0f, 144.0f, 128.0f},
                     movement::box({16.0f, 16.0f, 0.0f}, {272.0f, 112.0f, 128.0f}, "wall"),
                     movement::spawn({0.0f, 0.0f, 24.0f}, 0.0f, 0) +
                         movement::spawn({0.0f, 128.0f, 24.0f}, 0.0f, 0) +
                         movement::spawn({160.0f, 0.0f, 24.0f}, 180.0f, 1) +
                         movement::spawn({160.0f, 128.0f, 24.0f}, 180.0f, 1));
    const NavGraph graph = buildNavGraph(map);
    const int goal = nav::nodeAt(graph, 288.0f, 0.0f, 0.0f);
    REQUIRE(goal >= 0);
    const glm::vec3 destination = nav::originOf(graph, goal);
    World world;
    startWorld(world, map, twoOnEachTeam());
    players::kill(world, players::kTeammate);
    PathFollower follower;
    follower.reset(kSlot, -1);
    for (int call = 0; call < 2 * kFixtureLimitTicks && follower.stuckEvents() < 2; ++call) {
        stepAndTick(world, follower, graph, kSlot, destination, 0.0f);
    }
    REQUIRE(follower.stuckEvents() == 2);
    players::kill(world, players::kEnemy);
    checkArrival(travel(world, follower, graph, kSlot, goal, 2 * kFixtureLimitTicks));
}

// Decision 362. The player is blocked on a ledge with no way up, and it falls beside the ledge when
// its stuck window ends. The nearest node is then on the floor.
TEST_CASE("path follower: a stuck search with no path gives no command") {
    const float ledge = 50.0f;
    const MapData map = stepMap(ledge);
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 goal = nodeOrigin(graph, {96.0f, 0.0f}, ledge);
    World world;
    startWorld(world, map, neutralMatchConfig());
    const glm::vec3 start(2.0f, 0.0f, goal.z);
    players::placeOnGround(world, players::kEnemy, {33.0f, 0.0f, goal.z});
    players::placeOnGround(world, kSlot, start);
    PathFollower follower;
    follower.reset(kSlot, -1);
    for (int call = 0; call < kStuckWindowTicks; ++call) {
        stepAndTick(world, follower, graph, kSlot, goal, 0.0f);
    }
    REQUIRE(follower.stuckEvents() == 0);
    REQUIRE_FALSE(follower.path().empty());

    players::placeInAir(world, kSlot, {0.0f, 0.0f, goal.z - 26.0f});
    CHECK(isNoCommand(follower.step(world, graph, goal, 0.0f)));
    CHECK(follower.stuckEvents() == 1);
    CHECK(follower.path().empty());
}

// Interface of T19: a new window starts after each call that is not a travel call.
TEST_CASE("path follower: a call without travel starts a new stuck window (table: 3 rows)") {
    const MapData map = corridorMap();
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 goal = nodeOrigin(graph, {288.0f, 0.0f}, 0.0f);
    enum class Pause : std::uint8_t { Freeze, Flight, Stand };
    for (const Pause pause : {Pause::Freeze, Pause::Flight, Pause::Stand}) {
        CAPTURE(static_cast<int>(pause));
        World world;
        startWorld(world, map, neutralMatchConfig());
        // The enemy of slot 5 stands on the node (160, 0) and blocks the player.
        players::placeOnGround(world, kSlot, nodeOrigin(graph, {128.0f, 0.0f}, 0.0f));
        PathFollower follower;
        follower.reset(kSlot, -1);
        for (int call = 0; call < kStuckWindowTicks - 1; ++call) {
            stepAndTick(world, follower, graph, kSlot, goal, 0.0f);
        }
        const WorldState travelling = world.state();
        WorldState paused = travelling;
        if (pause == Pause::Flight) {
            paused.players[static_cast<std::size_t>(kSlot)].onJumpPad = true;
        } else if (pause == Pause::Freeze) {
            paused.phase = MatchPhase::Freeze;
        }
        world.restoreState(paused);
        CHECK(isNoCommand(pause == Pause::Stand ? follower.stand(world, graph, 0.0f)
                                                : follower.step(world, graph, goal, 0.0f)));
        world.restoreState(travelling);
        for (int call = 0; call < kStuckWindowTicks; ++call) {
            stepAndTick(world, follower, graph, kSlot, goal, 0.0f);
        }
        CHECK(follower.stuckEvents() == 0);
        stepAndTick(world, follower, graph, kSlot, goal, 0.0f);
        CHECK(follower.stuckEvents() == 1); // the new window is a full one
    }
}

// Interface of T19: a call with no path is no travel call. The ledge is 200 high and has no way up.
TEST_CASE("path follower: a call with no path starts a new stuck window") {
    const float ledge = 200.0f;
    const MapData map = stepMap(ledge);
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 goal = nodeOrigin(graph, {0.0f, 0.0f}, 0.0f);
    World world;
    startWorld(world, map, neutralMatchConfig());
    players::placeOnGround(world, kSlot, nodeOrigin(graph, {-64.0f, 0.0f}, 0.0f));
    players::placeOnGround(world, players::kEnemy, nodeOrigin(graph, {-32.0f, 0.0f}, 0.0f));
    PathFollower follower;
    follower.reset(kSlot, -1);
    for (int call = 0; call < kStuckWindowTicks - 1; ++call) {
        stepAndTick(world, follower, graph, kSlot, goal, 0.0f);
    }
    stepAndTick(world, follower, graph, kSlot, nodeOrigin(graph, {96.0f, 0.0f}, ledge), 0.0f);
    REQUIRE(follower.path().empty());
    for (int call = 0; call < kStuckWindowTicks; ++call) {
        stepAndTick(world, follower, graph, kSlot, goal, 0.0f);
    }
    CHECK(follower.stuckEvents() == 0);
    stepAndTick(world, follower, graph, kSlot, goal, 0.0f);
    CHECK(follower.stuckEvents() == 1);
}

// Decision 358. The first waypoint is on the block, at the end of a jump link.
TEST_CASE("path follower: a player that already stands on the block does not jump") {
    const float block = 40.0f;
    const MapData map = stepMap(block);
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 goal = nodeOrigin(graph, {96.0f, 0.0f}, block);
    World world;
    startWorld(world, map, neutralMatchConfig());
    players::placeOnGround(world, kSlot, nodeOrigin(graph, {0.0f, 0.0f}, 0.0f));
    PathFollower follower;
    follower.reset(kSlot, -1);
    REQUIRE((follower.step(world, graph, goal, 0.0f).buttons & kButtonJump) != 0);
    // The follower never jumps on two calls in a row, so the call after the next one decides.
    static_cast<void>(follower.step(world, graph, goal, 0.0f));
    REQUIRE((follower.step(world, graph, goal, 0.0f).buttons & kButtonJump) != 0);
    static_cast<void>(follower.step(world, graph, goal, 0.0f));

    players::placeOnGround(world, kSlot, {12.0f, 0.0f, goal.z});
    const UserCmd cmd = follower.step(world, graph, goal, 0.0f);
    REQUIRE_FALSE(follower.path().empty());
    CHECK(follower.path().front() == nodeOrigin(graph, {32.0f, 0.0f}, block));
    CHECK(moves(cmd));
    CHECK((cmd.buttons & kButtonJump) == 0);
}

// Plan of T19, step 5: a waypoint that the player has passed. The player is more than
// kPathArriveDistance from the node (0, 0) and nearer to the next one.
TEST_CASE("path follower: a waypoint that the player has passed is removed") {
    const MapData map = yardMap();
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 passed = nodeOrigin(graph, {0.0f, 0.0f}, 0.0f);
    const glm::vec3 goal = nodeOrigin(graph, {192.0f, 0.0f}, 0.0f);
    World world;
    startWorld(world, map, twoOnEachTeam());
    const glm::vec3 start = passed + glm::vec3(15.5f, 12.0f, 0.0f);
    players::placeOnGround(world, kSlot, start);
    REQUIRE(nearestNavNode(graph, start) == nav::nodeAt(graph, 0.0f, 0.0f, 0.0f));
    PathFollower follower;
    follower.reset(kSlot, -1);
    static_cast<void>(follower.step(world, graph, goal, 0.0f));
    REQUIRE_FALSE(follower.path().empty());
    CHECK(follower.path().front().x > passed.x);
}

// Decision 356. The straight way from the player to the waypoint after the corner hits the wall.
TEST_CASE("path follower: a sidestep keeps the waypoint at a corner") {
    const MapData map = cornerMap();
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 corner = nodeOrigin(graph, {32.0f, 0.0f}, 0.0f);
    const glm::vec3 goal = nodeOrigin(graph, {32.0f, 96.0f}, 0.0f);
    World world;
    startWorld(world, map, twoOnEachTeam());
    players::placeOnGround(world, kSlot, {-40.0f, 0.0f, corner.z});
    players::placeOnGround(world, players::kTeammate, {10.0f, 0.0f, corner.z});
    PathFollower follower;
    follower.reset(kSlot, -1);
    static_cast<void>(follower.step(world, graph, goal, 0.0f));
    REQUIRE_FALSE(follower.path().empty());
    CHECK(follower.path().front() == corner);
}

// Decision 431. Both rows have the teammate at one place, 32 units from box to box. It stands
// behind the near goal and in front of the far one.
TEST_CASE("path follower: a teammate behind the goal gives no sidestep") {
    const MapData map = yardMap();
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 nearGoal = nodeOrigin(graph, {0.0f, 0.0f}, 0.0f);
    const glm::vec3 farGoal = nodeOrigin(graph, {192.0f, 0.0f}, 0.0f);
    World world;
    startWorld(world, map, twoOnEachTeam());
    players::placeOnGround(world, kSlot, {-22.0f, 0.0f, nearGoal.z});
    players::placeOnGround(world, players::kTeammate, {40.0f, 0.0f, nearGoal.z});
    PathFollower follower;
    follower.reset(kSlot, -1);
    CHECK(isSameDirection(wishDirection(follower.step(world, graph, nearGoal, 0.0f)), kEast));
    follower.reset(kSlot, -1);
    CHECK(isSameDirection(wishDirection(follower.step(world, graph, farGoal, 0.0f)), kSouth));
}

// Decision 431. The goal is 32 units away behind a wall, and the way to it leads east around the
// wall. The teammate on that way is 40 units from box to box.
TEST_CASE("path follower: a near goal behind a wall does not hide a teammate on the way") {
    const MapData map = thinWallMap();
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 start = nodeOrigin(graph, {0.0f, 0.0f}, 0.0f);
    const glm::vec3 goal = nodeOrigin(graph, {0.0f, 32.0f}, 0.0f);
    World world;
    startWorld(world, map, twoOnEachTeam());
    players::placeOnGround(world, kSlot, start);
    PathFollower follower;
    follower.reset(kSlot, -1);
    REQUIRE(isSameDirection(wishDirection(follower.step(world, graph, goal, 0.0f)), kEast));
    REQUIRE(follower.path().size() > 1);
    players::placeOnGround(world, players::kTeammate, start + glm::vec3(70.0f, 0.0f, 0.0f));
    CHECK(isSameDirection(wishDirection(follower.step(world, graph, goal, 0.0f)), kSouth));
}

// Decision 431. The teammate is on the line, 4 units from box to box, and moves north.
TEST_CASE("path follower: a moving teammate with a higher slot makes way (table: 4 rows)") {
    struct Row {
        int slot;
        int teammate;
        float speed;
        glm::vec2 wish;
    };
    const std::vector<Row> rows = {
        {kSlot, players::kTeammate, kRightOfWaySpeed + 1.0f, kEast},
        {kSlot, players::kTeammate, kRightOfWaySpeed - 1.0f, kSouth},
        {players::kTeammate, kSlot, kRightOfWaySpeed + 1.0f, kSouth},
        {players::kTeammate, kSlot, 0.0f, kSouth},
    };
    const MapData map = yardMap();
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 goal = nodeOrigin(graph, {160.0f, 0.0f}, 0.0f);
    for (const Row &row : rows) {
        CAPTURE(row.slot);
        CAPTURE(row.speed);
        World world;
        startWorld(world, map, twoOnEachTeam());
        players::placeOnGround(world, row.slot, {-110.0f, 0.0f, goal.z});
        put(world, row.teammate, {-76.0f, 0.0f, goal.z}, {0.0f, row.speed, 0.0f});
        PathFollower follower;
        follower.reset(row.slot, -1);
        const UserCmd cmd = follower.step(world, graph, goal, 0.0f);
        CHECK(isSameDirection(wishDirection(cmd), row.wish));
    }
}

// Decision 431. The world never ticks, so the test alone moves the teammate from one side of the
// line to the other.
TEST_CASE("path follower: a follower keeps the side of its sidestep for a while") {
    const MapData map = yardMap();
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 goal = nodeOrigin(graph, {160.0f, 0.0f}, 0.0f);
    const glm::vec3 southOfLine(-76.0f, -10.0f, goal.z);
    const glm::vec3 northOfLine(-76.0f, 10.0f, goal.z);
    const glm::vec3 away(-224.0f, 160.0f, goal.z);
    World world;
    startWorld(world, map, twoOnEachTeam());
    players::placeOnGround(world, kSlot, {-110.0f, 0.0f, goal.z});
    PathFollower follower;
    const auto wishBeside = [&](glm::vec3 teammate) {
        players::placeOnGround(world, players::kTeammate, teammate);
        return wishDirection(follower.step(world, graph, goal, 0.0f));
    };
    for (const int callsWithout : {0, kSideHoldTicks - 1, kSideHoldTicks}) {
        CAPTURE(callsWithout);
        follower.reset(kSlot, -1);
        REQUIRE(isSameDirection(wishBeside(southOfLine), kNorth));
        for (int call = 0; call < callsWithout; ++call) {
            REQUIRE(isSameDirection(wishBeside(away), kEast));
        }
        const bool isFree = callsWithout == kSideHoldTicks;
        CHECK(isSameDirection(wishBeside(northOfLine), isFree ? kSouth : kNorth));
    }
}

// Decision 431. A player that sidesteps and does not move stands at a wall. The world never ticks,
// so the player keeps the speed of its row.
TEST_CASE("path follower: a sidestep that gets nowhere changes its side") {
    const MapData map = yardMap();
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 goal = nodeOrigin(graph, {160.0f, 0.0f}, 0.0f);
    World world;
    startWorld(world, map, twoOnEachTeam());
    players::placeOnGround(world, players::kTeammate, {-76.0f, -10.0f, goal.z});
    for (const float speed : {0.0f, kSideWallSpeed}) {
        CAPTURE(speed);
        put(world, kSlot, {-110.0f, 0.0f, goal.z}, {0.0f, speed, 0.0f});
        PathFollower follower;
        follower.reset(kSlot, -1);
        for (int call = 0; call < 3 * kSideWallTicks; ++call) {
            CAPTURE(call);
            const bool isTurned = speed == 0.0f && (call / kSideWallTicks) % 2 == 1;
            const UserCmd cmd = follower.step(world, graph, goal, 0.0f);
            CHECK(isSameDirection(wishDirection(cmd), isTurned ? kSouth : kNorth));
        }
    }
}

// Decision 356. The way over a low block is free, but the player must jump onto it, and only the
// waypoint at the end of the jump link makes it jump.
TEST_CASE("path follower: a sidestep keeps a waypoint on another height") {
    const float block = 22.0f;
    const MapData map = nav::roomMap({-112.0f, -112.0f, 0.0f}, {112.0f, 112.0f, 128.0f},
                                     movement::box({16.0f, -112.0f, 0.0f}, {112.0f, 112.0f, block}),
                                     movement::spawn({-96.0f, -96.0f, 24.0f}, 0.0f, 0) +
                                         movement::spawn({-96.0f, 96.0f, 24.0f}, 0.0f, 0) +
                                         movement::spawn({-32.0f, -96.0f, 24.0f}, 180.0f, 1) +
                                         movement::spawn({-32.0f, 96.0f, 24.0f}, 180.0f, 1));
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 floor = nodeOrigin(graph, {0.0f, 0.0f}, 0.0f);
    const glm::vec3 onBlock = nodeOrigin(graph, {32.0f, 0.0f}, block);
    World world;
    startWorld(world, map, twoOnEachTeam());
    players::placeOnGround(world, kSlot, {-20.0f, 0.0f, floor.z});
    players::placeOnGround(world, players::kTeammate, {56.0f, 0.0f, onBlock.z});
    PathFollower follower;
    follower.reset(kSlot, -1);
    static_cast<void>(follower.step(world, graph, nodeOrigin(graph, {96.0f, 0.0f}, block), 0.0f));
    REQUIRE_FALSE(follower.path().empty());
    CHECK(follower.path().front() == onBlock);
}

// Decisions 355 and 356. The pad throws the player onto the edge of a ledge, so the straight way
// from the player to the landing is free of walls. The node on the pad must stay all the same.
TEST_CASE("path follower: a sidestep keeps the node on a jump pad") {
    const float ledge = 200.0f;
    const MapData map =
        nav::roomMap({-112.0f, -112.0f, 0.0f}, {496.0f, 112.0f, 512.0f},
                     movement::box({312.0f, -112.0f, 0.0f}, {496.0f, 112.0f, ledge}),
                     movement::spawn({-96.0f, -96.0f, 24.0f}, 0.0f, 0) +
                         movement::spawn({-96.0f, 96.0f, 24.0f}, 0.0f, 0) +
                         movement::spawn({0.0f, -96.0f, 24.0f}, 180.0f, 1) +
                         movement::spawn({0.0f, 96.0f, 24.0f}, 180.0f, 1) +
                         movement::jumpPad({64.0f, -112.0f, 0.0f}, {80.0f, 112.0f, 8.0f},
                                           {220.0f, 0.0f, 280.0f}));
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 pad = nodeOrigin(graph, {64.0f, 0.0f}, 0.0f);
    const glm::vec3 landing = nodeOrigin(graph, {320.0f, 0.0f}, ledge);
    const NavPath route = nav::pathBetween(graph, nav::nodeAt(graph, 0.0f, 0.0f, 0.0f),
                                           nav::nodeAt(graph, 320.0f, 0.0f, ledge));
    REQUIRE(countLinks(graph, route, NavLinkKind::JumpPad) == 1);
    World world;
    startWorld(world, map, twoOnEachTeam());
    players::placeOnGround(world, kSlot, nodeOrigin(graph, {0.0f, 0.0f}, 0.0f));
    players::placeOnGround(world, players::kTeammate, {44.0f, 0.0f, pad.z});
    PathFollower follower;
    follower.reset(kSlot, -1);
    static_cast<void>(follower.step(world, graph, landing, 0.0f));
    REQUIRE_FALSE(follower.path().empty());
    CHECK(follower.path().front().z == pad.z);
}

// PLAN 9. A teammate or a human on another floor is not in the way.
TEST_CASE("path follower: a teammate on another floor is not in the way (table: 4 rows)") {
    const MapData map = bridgeMap();
    const NavGraph graph = buildNavGraph(map);
    for (const bool isOnBridge : {false, true}) {
        for (const bool isHuman : {false, true}) {
            CAPTURE(isOnBridge);
            CAPTURE(isHuman);
            const float own = isOnBridge ? kBridgeTop : 0.0f;
            const float other = isOnBridge ? 0.0f : kBridgeTop;
            const glm::vec3 start = nodeOrigin(graph, {-128.0f, 0.0f}, own);
            const glm::vec3 goal = nodeOrigin(graph, {128.0f, 0.0f}, own);
            const float side = isHuman ? -40.0f : 40.0f; // a human comes from behind
            const glm::vec3 mate =
                nodeOrigin(graph, {-128.0f, 0.0f}, other) + glm::vec3(side, 0.0f, 0.0f);
            World world;
            startWorld(world, map, twoOnEachTeam());
            players::placeOnGround(world, kSlot, start);
            put(world, players::kTeammate, mate,
                {isHuman ? MoveTuning{}.maxSpeed : 0.0f, 0.0f, 0.0f});
            PathFollower follower;
            follower.reset(kSlot, isHuman ? players::kTeammate : -1);
            const UserCmd cmd = follower.step(world, graph, goal, 0.0f);
            REQUIRE_FALSE(follower.path().empty());
            CHECK(isSameDirection(wishDirection(cmd), unit(flat(follower.path().front() - start))));
        }
    }
}

// Decision 395. The player touches a jump pad while it stands. The follower knows of the flight all
// the same: it gives no command in the air, and after the landing the way starts on the ledge.
TEST_CASE("path follower: stand sees a jump pad flight and its landing (table: 2 rows)") {
    const float ledge = 200.0f;
    const MapData map =
        nav::roomMap({-112.0f, -112.0f, 0.0f}, {496.0f, 112.0f, 512.0f},
                     movement::box({312.0f, -112.0f, 0.0f}, {496.0f, 112.0f, ledge}),
                     movement::spawn({-96.0f, -96.0f, 24.0f}, 0.0f, 0) +
                         movement::spawn({-96.0f, 96.0f, 24.0f}, 180.0f, 1) +
                         movement::jumpPad({64.0f, -112.0f, 0.0f}, {80.0f, 112.0f, 8.0f},
                                           {384.0f, 0.0f, 280.0f}));
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 goal = nodeOrigin(graph, {448.0f, 64.0f}, ledge);
    for (const bool standsUntilLanding : {false, true}) {
        CAPTURE(standsUntilLanding);
        World world;
        startWorld(world, map, neutralMatchConfig());
        players::placeOnGround(world, kSlot, nodeOrigin(graph, {0.0f, 0.0f}, 0.0f));
        PathFollower follower;
        follower.reset(kSlot, -1);
        const auto player = [&]() -> const PlayerState & {
            return players::playerOf(world, kSlot);
        };
        const auto tick = [&](const UserCmd &cmd) {
            players::Commands cmds{};
            cmds[static_cast<std::size_t>(kSlot)] = cmd;
            world.tick(cmds);
        };
        for (int call = 0; call < 2 * kTickRate && !player().onJumpPad; ++call) {
            tick(follower.step(world, graph, goal, 0.0f));
        }
        REQUIRE(player().onJumpPad);
        // The pad is under the player for these calls only.
        while (player().onJumpPad) {
            tick(follower.stand(world, graph, 0.0f));
        }
        REQUIRE_FALSE(player().grounded);

        int commandsInFlight = 0;
        for (int call = 0; call < 5 * kTickRate && !player().grounded; ++call) {
            const UserCmd cmd = standsUntilLanding ? follower.stand(world, graph, 0.0f)
                                                   : follower.step(world, graph, goal, 0.0f);
            commandsInFlight += isNoCommand(cmd) ? 0 : 1;
            tick(cmd);
        }
        CHECK(commandsInFlight == 0);
        REQUIRE(player().grounded);
        REQUIRE(player().origin.z > ledge);
        static_cast<void>(follower.step(world, graph, goal, 0.0f));
        REQUIRE_FALSE(follower.path().empty());
        CHECK(follower.path().front().z > ledge);
    }
}

// Decisions 394 and 395. The human runs under the player, so the player is in its strip. A player
// that a jump pad has thrown flies to the target of the pad and does not yield.
TEST_CASE("path follower: stand yields in the air but not in a jump pad flight (table: 2 rows)") {
    const MapData map = yardMap();
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 onFloor = nodeOrigin(graph, {0.0f, 0.0f}, 0.0f);
    const glm::vec3 inAir = onFloor + glm::vec3(0.0f, 0.0f, 40.0f);
    for (const bool isPadFlight : {false, true}) {
        CAPTURE(isPadFlight);
        World world;
        startWorld(world, map, twoOnEachTeam());
        PathFollower follower;
        follower.reset(kSlot, players::kTeammate);
        players::placeInAir(world, kSlot, inAir);
        if (isPadFlight) {
            // The call in which the player is still on the pad.
            const WorldState offPad = world.state();
            WorldState onPad = offPad;
            onPad.players[static_cast<std::size_t>(kSlot)].onJumpPad = true;
            world.restoreState(onPad);
            CHECK(isNoCommand(follower.stand(world, graph, 0.0f)));
            world.restoreState(offPad);
        }
        put(world, players::kTeammate, onFloor - glm::vec3(kYieldStripLength * 0.5f, 0.0f, 0.0f),
            {MoveTuning{}.maxSpeed, 0.0f, 0.0f});
        REQUIRE_FALSE(players::playerOf(world, kSlot).onJumpPad);
        CHECK(moves(follower.stand(world, graph, 0.0f)) == !isPadFlight);
    }
}

// Decisions 362 and 395. The enemy blocks the short corridor of the ring once and then leaves it.
// The player stands for a while. Then it lands, so the follower searches again.
TEST_CASE("path follower: a blocked node gets free while the player stands (table: 2 rows)") {
    const MapData map = ringMap();
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 blockedNode = nodeOrigin(graph, {160.0f, 0.0f}, 0.0f);
    const glm::vec3 start = nodeOrigin(graph, {0.0f, 0.0f}, 0.0f);
    const glm::vec3 goal = nodeOrigin(graph, {288.0f, 0.0f}, 0.0f);
    for (const bool standsLong : {false, true}) {
        CAPTURE(standsLong);
        World world;
        startWorld(world, map, neutralMatchConfig());
        players::placeOnGround(world, players::kEnemy, blockedNode);
        PathFollower follower;
        follower.reset(kSlot, -1);
        for (int call = 0; call < kFixtureLimitTicks && follower.stuckEvents() == 0; ++call) {
            stepAndTick(world, follower, graph, kSlot, goal, 0.0f);
        }
        REQUIRE(follower.stuckEvents() == 1);
        REQUIRE_FALSE(holds(pathOf(follower), blockedNode));

        players::placeOnGround(world, players::kEnemy, nodeOrigin(graph, {160.0f, 128.0f}, 0.0f));
        players::placeInAir(world, kSlot, start);
        const int calls = standsLong ? kBlockedNodesTicks : kBlockedNodesTicks / 2;
        for (int call = 0; call < calls; ++call) {
            static_cast<void>(follower.stand(world, graph, 0.0f));
        }
        players::placeOnGround(world, kSlot, start);
        static_cast<void>(follower.step(world, graph, goal, 0.0f));
        CHECK(holds(pathOf(follower), blockedNode) == standsLong);
    }
}

// Decision 431. Only sidesteps in a row count for the change of the side. The player stands still
// in every call, as at a wall.
TEST_CASE("path follower: a call without a sidestep starts the count at a wall again") {
    const MapData map = yardMap();
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 goal = nodeOrigin(graph, {160.0f, 0.0f}, 0.0f);
    World world;
    startWorld(world, map, twoOnEachTeam());
    players::placeOnGround(world, kSlot, {-110.0f, 0.0f, goal.z});
    PathFollower follower;
    follower.reset(kSlot, -1);
    const auto wishBeside = [&](glm::vec3 teammate) {
        players::placeOnGround(world, players::kTeammate, teammate);
        return wishDirection(follower.step(world, graph, goal, 0.0f));
    };
    const glm::vec3 southOfLine(-76.0f, -10.0f, goal.z);
    for (int call = 0; call < kSideWallTicks; ++call) {
        REQUIRE(isSameDirection(wishBeside(southOfLine), kNorth));
    }
    REQUIRE(isSameDirection(wishBeside({-224.0f, 160.0f, goal.z}), kEast));
    CHECK(isSameDirection(wishBeside(southOfLine), kNorth));
}

// Decision 431. The player never moves, but its speed is too high for the change at a wall. The
// teammate is away in the call of the stuck event, so the next sidestep shows whether the side is
// free.
TEST_CASE("path follower: a stuck event frees the side of the sidestep") {
    const MapData map = yardMap();
    const NavGraph graph = buildNavGraph(map);
    const glm::vec3 goal = nodeOrigin(graph, {160.0f, 0.0f}, 0.0f);
    const glm::vec3 start(-110.0f, 0.0f, goal.z);
    World world;
    startWorld(world, map, twoOnEachTeam());
    put(world, kSlot, start, {0.0f, kSideWallSpeed, 0.0f});
    PathFollower follower;
    follower.reset(kSlot, -1);
    const auto wishBeside = [&](glm::vec3 teammate) {
        players::placeOnGround(world, players::kTeammate, teammate);
        return wishDirection(follower.step(world, graph, goal, 0.0f));
    };
    for (int call = 0; call < kStuckWindowTicks - 1; ++call) {
        REQUIRE(isSameDirection(wishBeside({-76.0f, -10.0f, goal.z}), kNorth));
    }
    int callsWithout = 0;
    while (follower.stuckEvents() == 0 && callsWithout < kSideHoldTicks - 1) {
        wishBeside({-224.0f, 160.0f, goal.z});
        ++callsWithout;
    }
    REQUIRE(follower.stuckEvents() == 1);
    // The teammate stands north of the new way. The follower skips the waypoint beside it, so the
    // way turns a little in this call.
    const glm::vec2 wish = wishBeside({-72.0f, 10.0f, goal.z});
    const glm::vec2 way = unit(glm::vec2(follower.path().front() - start));
    CHECK(isSameDirection(wish, glm::vec2(way.y, -way.x)));
}
