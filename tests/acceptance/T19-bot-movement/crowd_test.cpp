#include <doctest/doctest.h>

#include "bots/nav_graph.h"
#include "bots/path_follower.h"
#include "core/pcg32.h"
#include "map/map.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "follow.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <string>
#include <vector>

using namespace p341;
using namespace follow;

namespace {

const int kRunTicks = 5 * 60 * kTickRate; // PLAN 9: 37,500 ticks, 5 minutes
const int kRepeatTicks = 10 * kTickRate;  // plan.md, R8: 1,250 ticks
const int kMaxStuckSum = 10;              // PLAN 9: fewer than 10 stuck events in a run
const int kMinArrivals = 10;              // plan.md, choice 11: goals that each follower reaches
const float kTeamLineY = 64.0f;           // owner answer 1: team A north of it, team B south
const float kGoalGap = 64.0f;             // plan.md, choice 11: between the goals of two followers
const std::uint64_t kListStream = 19;     // the stream of the destination list
const float kMovedDistance = 32.0f;       // a player this far from its spawn point has moved
const std::array<std::uint64_t, 3> kSeeds = {1, 2, 3};

// What one run of 10 followers gave.
struct Crowd {
    std::uint64_t hash = 0;                  // of the world after the last tick
    std::array<int, kMaxPlayers> stuck{};    // stuckEvents() of each follower
    std::array<int, kMaxPlayers> arrivals{}; // goals that each follower reached
    std::vector<int> goals;                  // every drawn goal, in the order of the draws
    int movers = 0;                          // players that left their spawn point
    players::BrokenTicks invalid;            // ticks with isValid(world) false
    nav::Faults halves;                      // goals on the wrong side of the team line

    int stuckSum() const { return std::accumulate(stuck.begin(), stuck.end(), 0); }
};

// Team A draws from the nodes with Y of 64 or more, team B from those with Y of -64 or less.
bool isInHalf(int team, glm::vec3 origin) {
    return team == 0 ? origin.y >= kTeamLineY : origin.y <= -kTeamLineY;
}

bool hasJumpPadLink(const NavGraph &graph, int node) {
    for (const NavLink &link : navLinks(graph, node)) {
        if (link.kind == NavLinkKind::JumpPad) {
            return true;
        }
    }
    return false;
}

// The goals of one follower: the nodes of its half with a finite travel time from its spawn node
// and no jump pad link.
std::vector<int> poolOf(const NavGraph &graph, int team, int spawn) {
    const std::vector<float> times = navTravelTimes(graph, spawn);
    REQUIRE(times.size() == graph.nodes.size());
    std::vector<int> pool;
    for (int node = 0; node < nav::nodeCount(graph); ++node) {
        if (isInHalf(team, nav::originOf(graph, node)) &&
            times[static_cast<std::size_t>(node)] != kNavUnreachable &&
            !hasJumpPadLink(graph, node)) {
            pool.push_back(node);
        }
    }
    REQUIRE_FALSE(pool.empty());
    return pool;
}

// The next goal of the list: it draws again while the node is within 64 units of the goal of
// another follower. A follower with no goal has -1.
int draw(Pcg32 &rng, const std::vector<int> &pool, const NavGraph &graph,
         const std::array<int, kMaxPlayers> &goals) {
    for (;;) {
        const int node = pool[pcg32Next(rng) % pool.size()];
        bool isFree = true;
        for (const int other : goals) {
            isFree = isFree && (other < 0 || glm::distance(nav::originOf(graph, node),
                                                           nav::originOf(graph, other)) > kGoalGap);
        }
        if (isFree) {
            return node;
        }
    }
}

// Ten followers on arena01, each with its own world slot, for `ticks` ticks. `seed` seeds
// World::load and the destination list. A follower draws its next goal when it has reached its
// goal. Each run has its own world and its own followers.
Crowd runCrowd(const MapData &map, const NavGraph &graph, std::uint64_t seed, int ticks) {
    MatchConfig config = neutralMatchConfig();
    config.teamSize = kMaxTeamSize;
    World world;
    startWorld(world, map, config, seed);
    Pcg32 rng = pcg32Seed(seed, kListStream);

    std::array<PathFollower, kMaxPlayers> followers;
    std::array<std::vector<int>, kMaxPlayers> pools;
    std::array<glm::vec3, kMaxPlayers> starts{};
    std::array<int, kMaxPlayers> goals{};
    goals.fill(-1);
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        const auto index = static_cast<std::size_t>(slot);
        starts[index] = playerOf(world, slot).origin;
        const int spawn = nearestNavNode(graph, starts[index]);
        REQUIRE(nav::isNode(graph, spawn));
        REQUIRE(glm::distance(nav::originOf(graph, spawn), starts[index]) <=
                nav::kSpawnNodeDistance);
        pools[index] = poolOf(graph, teamOf(slot), spawn);
        followers[index].reset(slot, -1);
    }

    Crowd crowd;
    for (int tick = 0; tick < ticks; ++tick) {
        players::Commands cmds{};
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            const auto index = static_cast<std::size_t>(slot);
            int &goal = goals[index];
            if (goal < 0 || hasReached(playerOf(world, slot), nav::originOf(graph, goal))) {
                crowd.arrivals[index] += goal < 0 ? 0 : 1;
                goal = -1;
                goal = draw(rng, pools[index], graph, goals);
                crowd.goals.push_back(goal);
                if (!isInHalf(teamOf(slot), nav::originOf(graph, goal))) {
                    crowd.halves.add("slot " + std::to_string(slot) + " drew the node " +
                                     std::to_string(goal));
                }
            }
            cmds[index] =
                followers[index].step(world, graph, nav::originOf(graph, goal), yawOf(slot));
        }
        world.tick(cmds);
        crowd.invalid.add(tick, !isValid(world));
    }

    crowd.hash = world.hash();
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        const auto index = static_cast<std::size_t>(slot);
        crowd.stuck[index] = followers[index].stuckEvents();
        crowd.movers +=
            glm::distance(playerOf(world, slot).origin, starts[index]) > kMovedDistance ? 1 : 0;
    }
    return crowd;
}

} // namespace

// Criterion A4 (PLAN 9: the stuck check; owner answer 1; decision 133) and the worries "the slow
// case has no slow suite or runs in debug", "the slow test passes because the followers never
// move or never get a path", "the three seeds give one list", "the two teams draw from one pool"
// and "the stuck sum is per follower and not per run". The suite `slow` runs in release only.
TEST_CASE("crowd: 10 path followers on arena01 count under 10 stuck events in 37500 ticks on "
          "each of 3 seeds" *
          doctest::test_suite("slow")) {
    const MapData &map = nav::arena();
    const NavGraph &graph = nav::arenaGraph();
    std::vector<Crowd> runs;
    for (const std::uint64_t seed : kSeeds) {
        CAPTURE(seed);
        runs.push_back(runCrowd(map, graph, seed, kRunTicks));
        const Crowd &crowd = runs.back();
        MESSAGE("seed " << seed << ": " << crowd.stuckSum() << " stuck events");
        CHECK(crowd.stuckSum() < kMaxStuckSum);
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            CAPTURE(slot);
            CHECK(crowd.arrivals[static_cast<std::size_t>(slot)] >= kMinArrivals);
        }
        CAPTURE(crowd.invalid.firstTick);
        CHECK(crowd.invalid.count == 0);
        CHECK_MESSAGE(crowd.halves.count == 0, crowd.halves.report());
    }
    CHECK(runs[0].goals != runs[1].goals);
    CHECK(runs[0].goals != runs[2].goals);
    CHECK(runs[1].goals != runs[2].goals);
}

// Criterion R8 (ADR 9 rule 3) and the worry "two runs share one world".
TEST_CASE("crowd: two runs of 1250 ticks with 10 followers and equal seeds give equal hashes "
          "and equal stuck events") {
    const MapData &map = nav::arena();
    const NavGraph &graph = nav::arenaGraph();
    const Crowd first = runCrowd(map, graph, kSeeds[0], kRepeatTicks);
    const Crowd second = runCrowd(map, graph, kSeeds[0], kRepeatTicks);
    const Crowd other = runCrowd(map, graph, kSeeds[1], kRepeatTicks);

    CHECK(second.hash == first.hash);
    CHECK(second.stuck == first.stuck);
    CHECK(second.arrivals == first.arrivals);
    CHECK(second.goals == first.goals);
    // The runs do move the players, and another seed gives another run.
    CHECK(first.movers == kMaxPlayers);
    CHECK(other.hash != first.hash);
    CHECK(other.goals != first.goals);
}
