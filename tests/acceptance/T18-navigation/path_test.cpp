#include <doctest/doctest.h>

#include "bots/nav_graph.h"
#include "map/map.h"

#include "nav.h"

#include <cstddef>
#include <vector>

using namespace p341;
using namespace nav;

// Criterion A1 and the worries "a path test passes on an empty path or on a path whose steps are
// not links", "the spawn node is a node far from the spawn point" and "the zone target is a node
// outside the zone". spawnNode, laneNode and nearestZoneNode check where the node of each target
// stands, and checkPath checks each path step by step.
TEST_CASE("paths: every spawn point of arena01 has a path to the zone and to both lane points "
          "and to every other spawn point") {
    const MapData &map = arena();
    const NavGraph &graph = arenaGraph();
    REQUIRE(map.spawns.size() == 10);
    REQUIRE(map.lanePoints.size() == 2);

    std::vector<int> spawns;
    for (const SpawnPoint &spawn : map.spawns) {
        const int node = spawnNode(graph, spawn);
        REQUIRE_FALSE(contains(spawns, node)); // each spawn point has a node of its own
        spawns.push_back(node);
    }
    const std::vector<int> lanes = {laneNode(map, graph, 0), laneNode(map, graph, 1)};
    REQUIRE(lanes[0] != lanes[1]);

    for (std::size_t spawn = 0; spawn < spawns.size(); ++spawn) {
        CAPTURE(spawn);
        const int from = spawns[spawn];
        zonePath(map, graph, from);
        for (const int lane : lanes) {
            pathBetween(graph, from, lane);
        }
        for (const int other : spawns) {
            if (other != from) {
                pathBetween(graph, from, other);
            }
        }
    }
}
