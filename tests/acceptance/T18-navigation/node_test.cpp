#include <doctest/doctest.h>

#include "bots/nav_graph.h"
#include "map/map.h"
#include "sim/match_config.h"
#include "sim/trace.h"
#include "sim/world_state.h"

#include "nav.h"

#include <glm/glm.hpp>

#include <cmath>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace p341;
using namespace nav;

namespace {

const int kRoomColumns = 3; // the square room has the columns -3 to 3 on each axis
const float kPlayerHeight = kPlayerMaxs.z - kPlayerMins.z; // 56

float column(int index) { return kNavCellSize * static_cast<float>(index); }

// The nodes of the graph, each on the floor of height 0, are exactly the columns `expected`, in
// the order X, then Y.
void checkFloorNodes(const NavGraph &graph, const std::vector<glm::vec2> &expected) {
    REQUIRE(graph.nodes.size() == expected.size());
    Faults faults;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        const glm::vec3 origin = graph.nodes[i].origin;
        if (origin.x != expected[i].x || origin.y != expected[i].y || !restsOn(origin.z, 0.0f)) {
            faults.add("node " + std::to_string(i) + " at " + text(origin));
        }
    }
    CHECK_MESSAGE(faults.count == 0, faults.report());
}

} // namespace

// Criterion R1 (PLAN 9: sample the floor every 32 units) and the worry "a node stands in a wall".
// The room has 7 x 7 free columns. The pillar holds the column (0, 0), and the walls hold every
// column past 96.
TEST_CASE("nodes: a flat room has one node on each free grid position") {
    const MapData map = pillarRoom();
    const NavGraph graph = buildNavGraph(map);

    std::vector<glm::vec2> expected;
    for (int x = -kRoomColumns; x <= kRoomColumns; ++x) {
        for (int y = -kRoomColumns; y <= kRoomColumns; ++y) {
            if (x != 0 || y != 0) {
                expected.emplace_back(column(x), column(y));
            }
        }
    }
    checkFloorNodes(graph, expected);
    checkNodeRules(map, graph);
}

// Criterion R1 (stacked floors) and the worry "a platform with less than 56 of room gives a floor
// node". A platform 96 x 96 and 16 thick hangs over the 3 x 3 columns around (0, 0). The room
// under it is 1 unit more or 1 unit less than the player box: a resting box stands 0.03125 over
// the floor, so a room of exactly 56 is no clear case.
TEST_CASE("nodes: a platform gives a second node below it only with room for the player box "
          "(table: 2 rows)") {
    struct Row {
        std::string name;
        float room; // from the floor to the bottom of the platform
        bool nodeBelow;
    };
    const std::vector<Row> rows = {
        {"room for the box", kPlayerHeight + 1.0f, true},
        {"too low", kPlayerHeight - 1.0f, false},
    };
    const float thickness = 16.0f;
    const std::size_t columns = 49;
    const std::size_t covered = 9;
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const float top = row.room + thickness;
        const MapData map =
            squareRoom(256.0f, movement::box({-48.0f, -48.0f, row.room}, {48.0f, 48.0f, top}));
        const NavGraph graph = buildNavGraph(map);

        // Every column has one node, and each covered column has a second one when the box fits.
        CHECK(graph.nodes.size() == (row.nodeBelow ? columns + covered : columns));
        for (int x = -1; x <= 1; ++x) {
            for (int y = -1; y <= 1; ++y) {
                CAPTURE(x);
                CAPTURE(y);
                CHECK(nodeAt(graph, column(x), column(y), top) >= 0);
                CHECK((nodeAt(graph, column(x), column(y), 0.0f) >= 0) == row.nodeBelow);
            }
        }
        // The column beside the platform keeps its floor node in both rows.
        CHECK(nodeAt(graph, column(2), 0.0f, 0.0f) >= 0);
        CHECK(nodeAt(graph, column(2), 0.0f, top) == -1);
        checkNodeRules(map, graph);
    }
}

// Criterion R1 (a slope with normal Z under 0.7 gives no node). A wedge fills the room from X -16
// to the east wall. The four columns X 0 to 96 stand over it, and the column X -32 is 1 unit
// clear of it.
TEST_CASE("nodes: a slope has nodes only when a player can walk on it (table: 2 rows)") {
    struct Row {
        std::string name;
        float height; // of the wedge at the east wall, over a length of 128
        bool walkable;
    };
    const std::vector<Row> rows = {
        {"gentle", 64.0f, true},
        {"steep", 192.0f, false},
    };
    const float length = 128.0f;
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const float normalZ = length / std::sqrt(length * length + row.height * row.height);
        REQUIRE((normalZ >= MoveTuning{}.minWalkNormalZ) == row.walkable);
        const MapData map = squareRoom(256.0f, movement::wedge(-16.0f, length, row.height));
        const NavGraph graph = buildNavGraph(map);

        Faults faults;
        int onFloor = 0;
        int onSlope = 0;
        for (const NavNode &node : graph.nodes) {
            if (node.origin.x < 0.0f) {
                onFloor += restsOn(node.origin.z, 0.0f) ? 1 : 0;
            } else {
                ++onSlope;
                // The origin is over the slope by the height of the box corner that touches it.
                const float touch = (node.origin.x + kPlayerMaxs.x + 16.0f) * row.height / length;
                if (!restsOn(node.origin.z, touch)) {
                    faults.add("node at " + text(node.origin) + " is not on the slope");
                }
            }
        }
        CHECK(onFloor == 3 * 7);
        CHECK(onSlope == (row.walkable ? 4 * 7 : 0));
        CHECK_MESSAGE(faults.count == 0, faults.report());
        checkNodeRules(map, graph);
    }
}

// Criterion R1 on the real map, and the worry "a node stands in a wall or on the roof of the map".
// The second half is the other direction: the test finds the standing positions on the flat top
// of every brush with its own traces, and each of them must be a node. This covers the stacked
// floors of arena01: the crates, the boost blocks, the catwalks and the shelves.
TEST_CASE("nodes: every node of arena01 is a standing position and no standing position on a "
          "flat top is missing") {
    const MapData &map = arena();
    const NavGraph &graph = arenaGraph();
    REQUIRE_FALSE(graph.nodes.empty());
    checkNodeRules(map, graph);

    std::map<std::pair<float, float>, std::vector<float>> columns; // the heights of its nodes
    for (const NavNode &node : graph.nodes) {
        columns[{node.origin.x, node.origin.y}].push_back(node.origin.z);
    }

    int standing = 0;
    Faults missing;
    for (const Brush &brush : map.brushes) {
        // Where a player rests on the top of this brush.
        const float z = brush.maxs.z - kPlayerMins.z + kTraceStopDistance;
        const int firstX =
            static_cast<int>(std::ceil((brush.mins.x - kPlayerMaxs.x) / kNavCellSize));
        const int lastX =
            static_cast<int>(std::floor((brush.maxs.x + kPlayerMaxs.x) / kNavCellSize));
        const int firstY =
            static_cast<int>(std::ceil((brush.mins.y - kPlayerMaxs.y) / kNavCellSize));
        const int lastY =
            static_cast<int>(std::floor((brush.maxs.y + kPlayerMaxs.y) / kNavCellSize));
        for (int x = firstX; x <= lastX; ++x) {
            for (int y = firstY; y <= lastY; ++y) {
                const glm::vec3 position(column(x), column(y), z);
                if (!isStanding(map, position)) {
                    continue;
                }
                ++standing;
                bool found = false;
                for (const float nodeZ : columns[{position.x, position.y}]) {
                    found = found || isNear(nodeZ, z, kRestHeight);
                }
                if (!found) {
                    missing.add("no node at " + text(position));
                }
            }
        }
    }
    // The floor of arena01 alone has thousands of standing positions.
    CHECK(standing > 1000);
    CHECK_MESSAGE(missing.count == 0, missing.report());
}
