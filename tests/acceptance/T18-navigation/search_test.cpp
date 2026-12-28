#include <doctest/doctest.h>

#include "bots/nav_graph.h"
#include "core/pcg32.h"
#include "map/map.h"
#include "sim/match_config.h"

#include "nav.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using namespace p341;
using namespace nav;

namespace {

const std::uint64_t kSeed = 18;
const int kPairCount = 24;

int randomNode(Pcg32 &rng, const NavGraph &graph) {
    return static_cast<int>(pcg32Next(rng) % static_cast<std::uint32_t>(graph.nodes.size()));
}

bool usesJumpPad(const NavGraph &graph, const NavPath &path) {
    for (std::size_t step = 1; step < path.nodes.size(); ++step) {
        const NavLink *link = linkBetween(graph, path.nodes[step - 1], path.nodes[step]);
        if (link != nullptr && link->kind == NavLinkKind::JumpPad) {
            return true;
        }
    }
    return false;
}

void checkNoPath(const NavPath &path) {
    CHECK(path.nodes.empty());
    CHECK(path.seconds == 0.0f);
    CHECK(path.length == 0.0f);
}

} // namespace

// Criterion R4 (PLAN 9: search with A*, cost in seconds) and the worry "A* gives a longer time
// than the search with no heuristic". The smallest time of each pair comes from a search of the
// test over navLinks, so neither function is checked against the other one only.
TEST_CASE("search: findNavPath and navTravelTimes give the smallest time for seeded pairs of "
          "arena01 nodes") {
    const MapData &map = arena();
    const NavGraph &graph = arenaGraph();
    REQUIRE_FALSE(graph.nodes.empty());

    Pcg32 rng = pcg32Seed(kSeed, 1);
    int found = 0;
    for (int i = 0; i < kPairCount; ++i) {
        const int from = randomNode(rng, graph);
        const int to = randomNode(rng, graph);
        CAPTURE(from);
        CAPTURE(to);
        const float smallest = searchTimes(graph, from)[static_cast<std::size_t>(to)];
        const std::vector<float> times = navTravelTimes(graph, from);
        REQUIRE(times.size() == graph.nodes.size());
        const NavPath path = findNavPath(graph, from, to);
        if (smallest == kNavUnreachable) {
            checkNoPath(path);
            CHECK(times[static_cast<std::size_t>(to)] == kNavUnreachable);
            continue;
        }
        ++found;
        checkPath(graph, path, from, to);
        CHECK(isNear(path.seconds, smallest, kTimeTolerance));
        CHECK(isNear(times[static_cast<std::size_t>(to)], smallest, kTimeTolerance));
    }
    CHECK(found > kPairCount / 2); // most pairs of arena01 have a path

    // One pair across the jump pad: the only way onto the north shelf.
    const int spawn = spawnNode(map, graph, 0, 0);
    const std::vector<int> shelf = nodesOn(map, graph, brushWith(map, kNorthShelf));
    REQUIRE_FALSE(shelf.empty());
    const NavPath up = pathBetween(graph, spawn, shelf.front());
    CHECK(usesJumpPad(graph, up));
    CHECK(isNear(up.seconds, searchTimes(graph, spawn)[static_cast<std::size_t>(shelf.front())],
                 kTimeTolerance));

    // One goal with no path: a boost block.
    const std::vector<int> block = nodesOn(map, graph, brushWith(map, kWestBoostBlock));
    REQUIRE_FALSE(block.empty());
    checkNoPath(findNavPath(graph, spawn, block.front()));
}

// Criterion R4, the refusals, and the worry "an index outside the graph reads past the vector"
// (the debug build runs with AddressSanitizer). The ledge is twice the jump height: a drop leads
// down and nothing leads up.
TEST_CASE("search: an index outside the graph or a goal with no path gives the empty path "
          "(table: 6 rows)") {
    const float height = 2.0f * kNavJumpHeight;
    const MapData map = stepRoom(height);
    const NavGraph graph = buildNavGraph(map);
    const int low = nodeAt(graph, 0.0f, 0.0f, 0.0f);
    const int high = nodeAt(graph, kNavCellSize, 0.0f, height);
    REQUIRE(low >= 0);
    REQUIRE(high >= 0);
    const int count = nodeCount(graph);

    struct Row {
        std::string name;
        int from, to;
    };
    const std::vector<Row> rows = {
        {"from -1", -1, low},        {"from nodes.size()", count, low},
        {"to -1", low, -1},          {"to nodes.size()", low, count},
        {"both outside", count, -1}, {"up the ledge", low, high},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        checkNoPath(findNavPath(graph, row.from, row.to));
    }

    // The contrast: the way down exists, and a path to the start itself is one node.
    const NavPath down = pathBetween(graph, high, low);
    CHECK(down.nodes.size() >= 2);
    const NavPath stay = pathBetween(graph, low, low);
    CHECK(stay.nodes.size() == 1);
    CHECK(stay.seconds == 0.0f);
    CHECK(stay.length == 0.0f);
}

// Criterion R5 (PLAN 9: one search with no heuristic gives the travel time to every target). The
// corridor is one row of 10 nodes, so the only way is the straight one.
TEST_CASE("travel times: a walk of 10 nodes along a corridor costs 9 cells at maxSpeed") {
    const MapData map = corridor();
    const NavGraph graph = buildNavGraph(map);
    const int length = 10;
    REQUIRE(nodeCount(graph) == length);
    const float cellSeconds = kNavCellSize / MoveTuning{}.maxSpeed;

    const int first = nodeAt(graph, 0.0f, 0.0f, 0.0f);
    REQUIRE(first >= 0);
    const std::vector<float> times = navTravelTimes(graph, first);
    REQUIRE(times.size() == graph.nodes.size());
    int last = first;
    for (int i = 0; i < length; ++i) {
        CAPTURE(i);
        last = nodeAt(graph, kNavCellSize * static_cast<float>(i), 0.0f, 0.0f);
        REQUIRE(last >= 0);
        CHECK(isNear(times[static_cast<std::size_t>(last)], static_cast<float>(i) * cellSeconds,
                     kTimeTolerance));
    }

    const NavPath path = pathBetween(graph, first, last);
    CHECK(path.nodes.size() == static_cast<std::size_t>(length));
    CHECK(isNear(path.seconds, static_cast<float>(length - 1) * cellSeconds, kTimeTolerance));
    CHECK(isNear(path.length, static_cast<float>(length - 1) * kNavCellSize, kLengthTolerance));
}

// Criterion R5 on the real map, with the refusal of navTravelTimes.
TEST_CASE("travel times: one search from a spawn node of arena01 gives the smallest time to "
          "every node") {
    const MapData &map = arena();
    const NavGraph &graph = arenaGraph();
    const int start = spawnNode(map, graph, 0, 0);

    const std::vector<float> times = navTravelTimes(graph, start);
    REQUIRE(times.size() == graph.nodes.size());
    CHECK(times[static_cast<std::size_t>(start)] == 0.0f);

    const std::vector<float> smallest = searchTimes(graph, start);
    Faults faults;
    int reached = 0;
    for (std::size_t node = 0; node < times.size(); ++node) {
        const bool same = smallest[node] == kNavUnreachable
                              ? times[node] == kNavUnreachable
                              : isNear(times[node], smallest[node], kTimeTolerance);
        reached += smallest[node] == kNavUnreachable ? 0 : 1;
        if (!same) {
            faults.add("node " + std::to_string(node) + ": " + movement::num(times[node]) +
                       " s, the smallest is " + movement::num(smallest[node]) + " s");
        }
    }
    CHECK_MESSAGE(faults.count == 0, faults.report());
    // arena01 has both: the floor is reached, and a boost block is not.
    CHECK(reached > 1000);
    CHECK(reached < nodeCount(graph));

    for (const int outside : {-1, nodeCount(graph)}) {
        CAPTURE(outside);
        const std::vector<float> none = navTravelTimes(graph, outside);
        REQUIRE(none.size() == graph.nodes.size());
        int unreachable = 0;
        for (const float value : none) {
            unreachable += value == kNavUnreachable ? 1 : 0;
        }
        CHECK(unreachable == nodeCount(graph));
    }
}
