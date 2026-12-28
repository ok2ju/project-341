#include <doctest/doctest.h>

#include "bots/nav_graph.h"
#include "map/map.h"
#include "sim/trace.h"
#include "sim/world_state.h"

#include "nav.h"
#include "rules.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <vector>

using namespace p341;
using namespace nav;

// Criterion A3: the measured rules of arena01 (PLAN 7, decisions 128 and 193), one case for each
// row of the table. If a case fails on a correct graph, the layout or a limit is wrong, and both
// are the owner's.

namespace {

// The limits of PLAN 7.
const float kZonePathMin = 2400.0f;  // [tune]
const float kZonePathMax = 3200.0f;  // [tune]
const float kSideDifference = 0.05f; // [tune]
const int kMaxDoorsSeen = 3;         // of 4
const float kRouteMinWidth = 128.0f;
const float kRouteRayZ = 28.0f; // plan.md: the height of the width rays

// The nodes whose origin is inside the box of the room, its faces included.
std::vector<int> roomNodes(const NavGraph &graph, const SpawnRoom &room) {
    std::vector<int> result;
    for (int node = 0; node < nodeCount(graph); ++node) {
        const glm::vec3 origin = originOf(graph, node);
        if (glm::all(glm::greaterThanEqual(origin, room.mins)) &&
            glm::all(glm::lessThanEqual(origin, room.maxs))) {
            result.push_back(node);
        }
    }
    return result;
}

} // namespace

// Rule 1 and the worries "the path length is the straight distance or the seconds" (checkPath
// sums the distances between the nodes of the path) and "a [tune] limit is a literal".
TEST_CASE("arena01 rules: the path from spawn index 0 to the zone is 2400 to 3200 units long on "
          "each side") {
    const MapData &map = arena();
    const NavGraph &graph = arenaGraph();
    for (const int side : {0, 1}) {
        CAPTURE(side);
        const NavPath path = zonePath(map, graph, spawnNode(map, graph, side, 0));
        CAPTURE(path.length);
        CHECK(path.length >= kZonePathMin);
        CHECK(path.length <= kZonePathMax);
    }
}

// Rule 2 and the worry "the two sides are compared with one side twice".
TEST_CASE("arena01 rules: the two sides differ by at most 5 percent on the way to the zone and "
          "to each lane point (table: 3 rows)") {
    const MapData &map = arena();
    const NavGraph &graph = arenaGraph();
    const int west = spawnNode(map, graph, 0, 0);
    const int east = spawnNode(map, graph, 1, 0);
    REQUIRE(originOf(graph, west).x < 0.0f); // side 0 is west
    REQUIRE(originOf(graph, east).x > 0.0f);

    struct Row {
        std::string name;
        float west, east;
    };
    const std::vector<Row> rows = {
        {"zone", zonePath(map, graph, west).length, zonePath(map, graph, east).length},
        {"lane 0", pathBetween(graph, west, laneNode(map, graph, 0)).length,
         pathBetween(graph, east, laneNode(map, graph, 0)).length},
        {"lane 2", pathBetween(graph, west, laneNode(map, graph, 1)).length,
         pathBetween(graph, east, laneNode(map, graph, 1)).length},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        CAPTURE(row.west);
        CAPTURE(row.east);
        const float shorter = std::min(row.west, row.east);
        const float longer = std::max(row.west, row.east);
        REQUIRE(shorter > 0.0f);
        CHECK((longer - shorter) / shorter <= kSideDifference);
    }
}

// Rule 3 and the worry "the sight test checks too few positions or aims at the floor so every ray
// is stopped". Every node of a room looks at every node of the other room and of the zone. A ray
// starts at the standing eye and ends at a node origin, 24 over the floor (plan.md, choice 6).
TEST_CASE("arena01 rules: no node of a spawn room sees a node of the other spawn room or of the "
          "zone") {
    const MapData &map = arena();
    const NavGraph &graph = arenaGraph();
    const ArenaRules rules = arenaRules();
    REQUIRE(rules.rooms.size() == 2);
    REQUIRE(rules.rooms[0].side == 0);
    REQUIRE(rules.rooms[1].side == 1);
    const std::array<std::vector<int>, 2> rooms = {roomNodes(graph, rules.rooms[0]),
                                                   roomNodes(graph, rules.rooms[1])};
    const std::vector<int> zone = zoneNodes(map, graph);
    REQUIRE_FALSE(zone.empty());

    // Each room holds the five spawn points of its side, so the box and the side belong together.
    // The control: inside one room a ray is free, so not every ray of this test is stopped.
    for (const int side : {0, 1}) {
        CAPTURE(side);
        for (int index = 0; index < kMaxSpawnsPerSide; ++index) {
            REQUIRE(contains(rooms[static_cast<std::size_t>(side)],
                             spawnNode(map, graph, side, index)));
        }
        REQUIRE(sees(map, eyeOf(graph, spawnNode(map, graph, side, 0)),
                     originOf(graph, spawnNode(map, graph, side, 1))));
    }

    Faults faults;
    for (const int west : rooms[0]) {
        for (const int east : rooms[1]) {
            if (sees(map, eyeOf(graph, west), originOf(graph, east))) {
                faults.add("the west room node " + std::to_string(west) +
                           " sees the east room node " + std::to_string(east));
            }
            if (sees(map, eyeOf(graph, east), originOf(graph, west))) {
                faults.add("the east room node " + std::to_string(east) +
                           " sees the west room node " + std::to_string(west));
            }
        }
    }
    for (const std::vector<int> &room : rooms) {
        for (const int node : room) {
            for (const int target : zone) {
                if (sees(map, eyeOf(graph, node), originOf(graph, target))) {
                    faults.add("the room node " + std::to_string(node) + " at " +
                               text(originOf(graph, node)) + " sees the zone node " +
                               std::to_string(target));
                }
            }
        }
    }
    CHECK_MESSAGE(faults.count == 0, faults.report());
}

// Rule 4 and the worry "the door test passes because no node sees any door". A door point is
// raised by 24, to the height of a node origin.
TEST_CASE("arena01 rules: no node sees more than 3 of the 4 zone doors and each door is seen") {
    const MapData &map = arena();
    const NavGraph &graph = arenaGraph();
    const ArenaRules rules = arenaRules();
    REQUIRE(rules.doors.size() == 4);
    REQUIRE_FALSE(graph.nodes.empty());

    Faults faults;
    std::array<int, 4> seenBy{};
    for (int node = 0; node < nodeCount(graph); ++node) {
        int seen = 0;
        for (std::size_t door = 0; door < rules.doors.size(); ++door) {
            const glm::vec3 point = rules.doors[door] - glm::vec3(0.0f, 0.0f, kPlayerMins.z);
            if (sees(map, eyeOf(graph, node), point)) {
                ++seen;
                ++seenBy[door];
            }
        }
        if (seen > kMaxDoorsSeen) {
            faults.add("node " + std::to_string(node) + " at " + text(originOf(graph, node)) +
                       " sees " + std::to_string(seen) + " doors");
        }
    }
    CHECK_MESSAGE(faults.count == 0, faults.report());
    for (std::size_t door = 0; door < seenBy.size(); ++door) {
        CAPTURE(door);
        CHECK(seenBy[door] > 0);
    }
}

// Rule 5 and the worry "the route test reads gap and never checks the map". This case needs no
// graph: it holds the numbers of the file against the brushes. From the middle of a route a ray
// reaches the point 1 unit before each end and is stopped before the point 1 unit past it, so the
// walls stand where the file says.
TEST_CASE("arena01 rules: every main route is at least 128 wide in the file and in the map") {
    const MapData &map = arena();
    const ArenaRules rules = arenaRules();
    REQUIRE(rules.rooms.size() == 2);
    REQUIRE(rules.doors.size() == 4);
    REQUIRE_FALSE(rules.routes.empty());

    for (const Route &route : rules.routes) {
        CAPTURE(route.name);
        CHECK(route.gap >= kRouteMinWidth);
        CHECK(isNear(route.gap, glm::distance(route.a, route.b), kLengthTolerance));

        const glm::vec3 lift(0.0f, 0.0f, kRouteRayZ);
        const glm::vec3 a = route.a + lift;
        const glm::vec3 b = route.b + lift;
        const glm::vec3 along = glm::normalize(b - a);
        const glm::vec3 middle = (a + b) * 0.5f;
        CHECK(sees(map, a + along, b - along));
        CHECK(sees(map, middle, a + along));
        CHECK_FALSE(sees(map, middle, a - along));
        CHECK(sees(map, middle, b - along));
        CHECK_FALSE(sees(map, middle, b + along));
    }
}
