#include <doctest/doctest.h>

#include "bots/nav_graph.h"
#include "core/pcg32.h"
#include "map/map.h"

#include "nav.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cstdint>

using namespace p341;
using namespace nav;

namespace {

const std::uint64_t kSeed = 18;
const int kPositionCount = 200;
const float kDistanceTolerance = 0.001f;

// The smallest distance from `position` to a node.
float smallestDistance(const NavGraph &graph, glm::vec3 position) {
    float smallest = glm::distance(graph.nodes.front().origin, position);
    for (const NavNode &node : graph.nodes) {
        smallest = std::min(smallest, glm::distance(node.origin, position));
    }
    return smallest;
}

} // namespace

// Criterion R6 (ADR 9 rule 3) and the worry "two builds differ".
TEST_CASE("repeat: two builds of the arena01 graph are equal") {
    const NavGraph &first = arenaGraph();
    const NavGraph second = buildNavGraph(arena());
    REQUIRE_FALSE(first.nodes.empty());
    REQUIRE_FALSE(first.links.empty());
    CHECK(difference(first, second) == "");
    CHECK(first.fastestLinkSpeed == second.fastestLinkSpeed);
}

// Criterion R6, the rule of nearestNavNode.
TEST_CASE("nearest: nearestNavNode gives the node with the smallest distance and the lower "
          "index on a tie and -1 for an empty graph") {
    const MapData map = kindsRoom();
    const NavGraph graph = buildNavGraph(map);
    REQUIRE_FALSE(graph.nodes.empty());

    // Seeded positions anywhere in the bounds of the map, also inside its walls.
    Pcg32 rng = pcg32Seed(kSeed, 1);
    for (int i = 0; i < kPositionCount; ++i) {
        const glm::vec3 unit(pcg32Unit(rng), pcg32Unit(rng), pcg32Unit(rng));
        const glm::vec3 position = map.mins + unit * (map.maxs - map.mins);
        CAPTURE(text(position));
        const int node = nearestNavNode(graph, position);
        REQUIRE(isNode(graph, node));
        CHECK(glm::distance(originOf(graph, node), position) <=
              smallestDistance(graph, position) + kDistanceTolerance);
    }

    // A tie: the point half way between two neighbours on the floor. The nodes are in the order
    // of X, so the west one has the lower index.
    const int west = nodeAt(graph, 64.0f, 0.0f, 0.0f);
    const int east = nodeAt(graph, 96.0f, 0.0f, 0.0f);
    REQUIRE(west >= 0);
    REQUIRE(east > west);
    const glm::vec3 between = (originOf(graph, west) + originOf(graph, east)) * 0.5f;
    REQUIRE(glm::distance(originOf(graph, west), between) ==
            glm::distance(originOf(graph, east), between));
    CHECK(nearestNavNode(graph, between) == west);

    CHECK(nearestNavNode(NavGraph{}, between) == -1);
}
