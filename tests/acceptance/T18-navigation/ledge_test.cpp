#include <doctest/doctest.h>

#include "bots/nav_graph.h"
#include "map/map.h"

#include "nav.h"

#include <cstddef>
#include <string>
#include <vector>

using namespace p341;
using namespace nav;

// Criterion A4 (decisions 85 and 127) and the worries "a ledge test passes because the ledge has
// no node", "the north shelf is reached by a walk or drop link and not by the pad" and "a boost
// block or the south shelf is reached by a jump link from a crate or a catwalk". Each claim is
// checked twice: with navTravelTimes, and with a search of the test over navLinks.
TEST_CASE("ledges: no spawn point reaches a boost block or the south shelf and the north shelf "
          "is reached through the jump pad only") {
    const MapData &map = arena();
    const NavGraph &graph = arenaGraph();

    struct Ledge {
        std::string name;
        Bounds bounds;
        bool reached;
    };
    const std::vector<Ledge> ledges = {
        {"west boost block", kWestBoostBlock, false},
        {"east boost block", kEastBoostBlock, false},
        {"south shelf", kSouthShelf, false},
        {"north shelf", kNorthShelf, true},
    };
    std::vector<std::vector<int>> nodes;
    for (const Ledge &ledge : ledges) {
        CAPTURE(ledge.name);
        const int brush = brushWith(map, ledge.bounds);
        REQUIRE(brush >= 0);
        nodes.push_back(nodesOn(map, graph, brush));
        REQUIRE_FALSE(nodes.back().empty());
    }

    REQUIRE(map.spawns.size() == 10);
    for (const SpawnPoint &spawn : map.spawns) {
        const int start = spawnNode(graph, spawn);
        CAPTURE(start);
        const std::vector<float> times = navTravelTimes(graph, start);
        REQUIRE(times.size() == graph.nodes.size());
        const std::vector<float> withPads = searchTimes(graph, start);
        const std::vector<float> noPads = searchTimes(graph, start, false);

        for (std::size_t i = 0; i < ledges.size(); ++i) {
            CAPTURE(ledges[i].name);
            Faults faults;
            for (const int node : nodes[i]) {
                const auto index = static_cast<std::size_t>(node);
                const std::string name =
                    "node " + std::to_string(node) + " at " + text(originOf(graph, node));
                if ((times[index] != kNavUnreachable) != ledges[i].reached) {
                    faults.add(name + ": navTravelTimes gives " + movement::num(times[index]));
                }
                if ((withPads[index] != kNavUnreachable) != ledges[i].reached) {
                    faults.add(name + ": the links give " + movement::num(withPads[index]));
                }
                if (noPads[index] != kNavUnreachable) {
                    faults.add(name + ": reached with no jump pad link");
                }
            }
            CHECK_MESSAGE(faults.count == 0, faults.report());
        }
    }
}
