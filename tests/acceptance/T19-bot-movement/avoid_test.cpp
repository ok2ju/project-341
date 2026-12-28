#include <doctest/doctest.h>

#include "bots/nav_graph.h"
#include "bots/path_follower.h"
#include "map/map.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "follow.h"

#include <glm/glm.hpp>

#include <cmath>
#include <string>
#include <vector>

using namespace p341;
using namespace follow;

namespace {

const float kYaw = 30.0f; // any yaw that lies on no axis

MatchConfig twoOnEachTeam() {
    MatchConfig config = neutralMatchConfig();
    config.teamSize = 2; // slots 0, 1, 5 and 6 are active
    return config;
}

// The origin of a player that stands on the floor of the yard at (x, y).
glm::vec3 onFloor(const NavGraph &graph, glm::vec2 at) {
    const int node = nav::nodeAt(graph, 0.0f, 0.0f, 0.0f);
    REQUIRE(node >= 0);
    return {at.x, at.y, nav::originOf(graph, node).z};
}

int nodeOn(const NavGraph &graph, glm::vec2 at) {
    const int node = nav::nodeAt(graph, at.x, at.y, 0.0f);
    REQUIRE(node >= 0);
    return node;
}

// Where the follower is against the strip of the human, by the yield rule of plan.md.
struct Strip {
    bool humanMoves = false; // a horizontal speed of at least 1
    float across = 0.0f;     // dot(rel, n)
    float edge = 0.0f;       // the box is beside the strip from this |across| on
};

Strip stripOf(const PlayerState &human, const PlayerState &follower) {
    const glm::vec2 velocity = flat(human.velocity);
    if (glm::length(velocity) < 1.0f) {
        return {};
    }
    const glm::vec2 d = unit(velocity);
    const glm::vec2 n(d.y, -d.x);
    return {
        .humanMoves = true,
        .across = glm::dot(flat(follower.origin - human.origin), n),
        .edge = (kYieldStripWidth * 0.5f) + (kPlayerMaxs.x * (std::abs(n.x) + std::abs(n.y))),
    };
}

} // namespace

// Criterion A2, the sidestep (PLAN 9), and the worries "the sidestep test passes because the
// teammate is not on the line or the gap is over 48", "the side of the turn is not checked", "an
// enemy or a dead player in the trace also turns the wish" and "the teammate is pushed away". The
// follower of slot 0 starts 14 units west of the node (-96, 0) and goes east along the row Y 0, so
// its movement direction is +X. The gap is the distance between the two player boxes.
TEST_CASE("avoid: a teammate inside the 48-unit trace turns the wish by 90 degrees away from it "
          "(table: 7 rows)") {
    const MapData map = yardMap();
    const NavGraph graph = buildNavGraph(map);
    const int follower = players::kMover;
    const glm::vec3 start = onFloor(graph, {-110.0f, 0.0f});
    const int goal = nodeOn(graph, {160.0f, 0.0f});
    const glm::vec3 target = nav::originOf(graph, goal);

    struct Row {
        std::string name;
        int blocker;
        glm::vec2 blockerAt;
        bool isDead;
        glm::vec2 wish;
        bool walksOn; // the follower then reaches the goal with no stuck event
    };
    const glm::vec2 east(1.0f, 0.0f);
    const glm::vec2 north(0.0f, 1.0f);
    const glm::vec2 south(0.0f, -1.0f);
    const std::vector<Row> rows = {
        // On the line: the right side of +X is south.
        {"a teammate on the line, gap 4", players::kTeammate, {-76.0f, 0.0f}, false, south, true},
        {"a teammate south of the line, gap 4",
         players::kTeammate,
         {-76.0f, -10.0f},
         false,
         north,
         true},
        {"a teammate north of the line, gap 4",
         players::kTeammate,
         {-76.0f, 10.0f},
         false,
         south,
         true},
        {"a teammate on the line, gap 40", players::kTeammate, {-40.0f, 0.0f}, false, south, false},
        // The contrasts: the wish is the movement direction.
        {"a teammate on the line, gap 60", players::kTeammate, {-20.0f, 0.0f}, false, east, false},
        {"an enemy on the line, gap 4", players::kEnemy, {-76.0f, 0.0f}, false, east, false},
        {"a dead teammate on the line, gap 4",
         players::kTeammate,
         {-76.0f, 0.0f},
         true,
         east,
         true},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World world;
        startWorld(world, map, twoOnEachTeam());
        players::placeOnGround(world, follower, start);
        players::placeOnGround(world, row.blocker, onFloor(graph, row.blockerAt));
        if (row.isDead) {
            players::kill(world, row.blocker);
        }
        const glm::vec3 blockerOrigin = playerOf(world, row.blocker).origin;
        CAPTURE(players::gapX(playerOf(world, follower), playerOf(world, row.blocker)));

        PathFollower walker;
        walker.reset(follower, -1);
        const UserCmd cmd = walker.step(world, graph, target, kYaw);
        // The fixture: the first waypoint lies straight east of the follower.
        REQUIRE_FALSE(walker.path().empty());
        REQUIRE(isSameDirection(unit(flat(walker.path().front() - start)), east));
        CHECK(commandFault(cmd, kYaw) == "");
        CHECK((cmd.buttons & kButtonJump) == 0);
        CAPTURE(text(wishDirection(cmd)));
        CHECK(isSameDirection(wishDirection(cmd), row.wish));

        if (row.walksOn) {
            players::advance(world, follower, cmd);
            checkArrival(travel(world, walker, graph, follower, goal, kFixtureLimitTicks));
            CHECK(walker.stuckEvents() == 0);
            CHECK(playerOf(world, row.blocker).origin == blockerOrigin);
        }
    }
}

// Criterion A2, the yield (PLAN 9, owner answers 2 and 4, choice 8), and the worries "the yield
// test uses the origin and not the box", "the yield wish is not at right angles or goes to the far
// edge", "a human that stands still has a strip", "the human of the other team is yielded to" and
// "the follower never leaves the strip". The follower is slot 1. `rel` is its origin minus the
// origin of the human. A human that walks east has d = (1, 0) and n = (0, -1): its right side.
TEST_CASE("avoid: a follower whose box is in the strip of the human of its team steps out at "
          "right angles toward the nearer edge (table: 13 rows)") {
    const MapData map = yardMap();
    const NavGraph graph = buildNavGraph(map);
    const int follower = players::kTeammate;
    const float speed = MoveTuning{}.maxSpeed * MoveTuning{}.walkSpeedFactor; // the human walks
    const glm::vec2 humanAt(-136.0f, 0.0f);
    const glm::vec2 east(speed, 0.0f);
    const glm::vec2 slant(speed * 0.6f, speed * 0.8f); // d = (0.6, 0.8), n = (0.8, -0.6)
    const glm::vec2 eastGoal(192.0f, 0.0f);
    const glm::vec2 westGoal(-224.0f, 0.0f);
    const glm::vec2 north(0.0f, 1.0f);
    const glm::vec2 south(0.0f, -1.0f);
    const glm::vec2 none(0.0f);

    struct Row {
        std::string name;
        int human;
        glm::vec2 humanAt;
        glm::vec2 velocity;
        glm::vec2 rel;
        glm::vec2 goal;
        glm::vec2 wish; // zero: no yield, the wish is the direction to the first waypoint
        bool leaves;    // after some ticks the box is beside the strip, on the side of the wish
    };
    const std::vector<Row> rows = {
        {"left of the centre line",
         players::kMover,
         humanAt,
         east,
         {80.0f, 8.0f},
         eastGoal,
         north,
         true},
        {"right of the centre line",
         players::kMover,
         humanAt,
         east,
         {80.0f, -8.0f},
         eastGoal,
         south,
         true},
        {"on the centre line: +n",
         players::kMover,
         humanAt,
         east,
         {80.0f, 0.0f},
         eastGoal,
         south,
         false},
        {"on its goal node",
         players::kMover,
         {-144.0f, -8.0f},
         east,
         {80.0f, 8.0f},
         {-64.0f, 0.0f},
         north,
         true},
        {"the box in the strip, the origin beside it",
         players::kMover,
         humanAt,
         east,
         {80.0f, 20.0f},
         eastGoal,
         north,
         false},
        {"the box in the end of the strip, the origin past it",
         players::kMover,
         humanAt,
         east,
         {105.0f, 0.0f},
         eastGoal,
         south,
         false},
        // 60 along d and 33 against n. The box reaches 21 along n, so it is in the strip.
        {"a slanted strip, the box in it",
         players::kMover,
         humanAt,
         slant,
         {9.6f, 67.8f},
         eastGoal,
         {-0.8f, 0.6f},
         false},
        // The contrasts: no yield.
        {"the human stands still",
         players::kMover,
         humanAt,
         none,
         {80.0f, 8.0f},
         eastGoal,
         none,
         false},
        {"over 96 ahead", players::kMover, humanAt, east, {124.0f, 0.0f}, eastGoal, none, false},
        {"behind the human", players::kMover, humanAt, east, {-44.0f, 0.0f}, westGoal, none, false},
        {"the box beside the strip",
         players::kMover,
         humanAt,
         east,
         {80.0f, 31.0f},
         eastGoal,
         none,
         false},
        // 60 along d and 40 against n.
        {"a slanted strip, the box beside it",
         players::kMover,
         humanAt,
         slant,
         {4.0f, 72.0f},
         eastGoal,
         none,
         false},
        {"the human is on the other team",
         players::kEnemy,
         humanAt,
         east,
         {80.0f, 8.0f},
         eastGoal,
         none,
         false},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World world;
        startWorld(world, map, twoOnEachTeam());
        const glm::vec3 origin = onFloor(graph, row.humanAt + row.rel);
        put(world, row.human, onFloor(graph, row.humanAt), glm::vec3(row.velocity, 0.0f));
        put(world, follower, origin, glm::vec3(0.0f));
        const int goal = nodeOn(graph, row.goal);
        const glm::vec3 target = nav::originOf(graph, goal);

        PathFollower walker;
        walker.reset(follower, row.human);
        const UserCmd cmd = walker.step(world, graph, target, kYaw);
        CHECK(commandFault(cmd, kYaw) == "");
        CAPTURE(text(wishDirection(cmd)));
        const bool yields = row.wish != none;
        if (yields) {
            CHECK(isSameDirection(wishDirection(cmd), row.wish));
            CHECK(cmd.buttons == 0); // a follower that yields presses no jump
        } else {
            // The fixture: the way to the first waypoint is not the way out of a strip.
            REQUIRE_FALSE(walker.path().empty());
            const glm::vec2 toWaypoint = unit(flat(walker.path().front() - origin));
            const glm::vec2 d = unit(row.velocity == none ? east : row.velocity);
            REQUIRE(std::abs(glm::dot(toWaypoint, glm::vec2(d.y, -d.x))) < 0.95f);
            CAPTURE(text(toWaypoint));
            CHECK(isSameDirection(wishDirection(cmd), toWaypoint));
        }
        if (!row.leaves) {
            continue;
        }

        // The human walks on, and the follower leaves the strip to the side of its wish.
        const float side = stripOf(playerOf(world, row.human), playerOf(world, follower)).across;
        REQUIRE(side != 0.0f);
        bool isOut = false;
        int tick = 0;
        for (; tick < kStuckWindowTicks && !isOut; ++tick) {
            players::Commands cmds{};
            cmds[static_cast<std::size_t>(follower)] = walker.step(world, graph, target, kYaw);
            cmds[static_cast<std::size_t>(row.human)] = players::forwardCmd(0.0f, kButtonWalk);
            world.tick(cmds);
            const Strip strip = stripOf(playerOf(world, row.human), playerOf(world, follower));
            isOut = strip.humanMoves && std::abs(strip.across) >= strip.edge &&
                    strip.across * side > 0.0f;
        }
        CAPTURE(tick);
        CHECK(isOut);
    }
}
