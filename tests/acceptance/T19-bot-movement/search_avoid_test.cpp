#include <doctest/doctest.h>

#include "bots/nav_graph.h"
#include "map/map.h"

#include "follow.h"

#include <string>
#include <vector>

using namespace p341;
using namespace follow;

// Criterion R7 (owner answer 3: findNavPath gets `avoid`) and the worry "the new path still passes
// the avoided node". The smallest time comes from a search of the test, so the result is not
// checked against findNavPath only.
TEST_CASE("search: an avoid on a node of the short corridor gives the path through the long "
          "corridor") {
    const MapData map = ringMap();
    const NavGraph graph = buildNavGraph(map);
    const int start = nav::nodeAt(graph, 0.0f, 0.0f, 0.0f);
    const int goal = nav::nodeAt(graph, 288.0f, 0.0f, 0.0f);
    const int shortNode = nav::nodeAt(graph, 160.0f, 0.0f, 0.0f);
    const int longNode = nav::nodeAt(graph, 160.0f, 128.0f, 0.0f);
    REQUIRE(start >= 0);
    REQUIRE(goal >= 0);
    REQUIRE(shortNode >= 0);
    REQUIRE(longNode >= 0);

    // The fixture: the path with three arguments takes the short corridor.
    const NavPath direct = nav::pathBetween(graph, start, goal);
    REQUIRE(direct.nodes.size() == 10);
    REQUIRE(nav::contains(direct.nodes, shortNode));

    const NavPath around = findNavPath(graph, start, goal, shortNode);
    nav::checkPath(graph, around, start, goal); // the rules of T18 hold for the result
    CHECK_FALSE(nav::contains(around.nodes, shortNode));
    CHECK(nav::contains(around.nodes, longNode));
    CHECK(around.seconds > direct.seconds);
    CHECK(nav::isNear(around.seconds, searchSeconds(graph, start, goal, shortNode),
                      nav::kTimeTolerance));
}

// Criterion R7 and the worry "avoid of from or to removes the path".
TEST_CASE("search: an avoid of -1 or the start or the goal or an index outside the graph avoids "
          "nothing (table: 4 rows)") {
    const MapData map = ringMap();
    const NavGraph graph = buildNavGraph(map);
    const int start = nav::nodeAt(graph, 0.0f, 0.0f, 0.0f);
    const int goal = nav::nodeAt(graph, 288.0f, 0.0f, 0.0f);
    REQUIRE(start >= 0);
    REQUIRE(goal >= 0);
    const NavPath direct = nav::pathBetween(graph, start, goal);

    struct Row {
        std::string name;
        int avoid;
    };
    const std::vector<Row> rows = {
        {"-1", -1},
        {"from", start},
        {"to", goal},
        {"nodes.size()", nav::nodeCount(graph)},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const NavPath path = findNavPath(graph, start, goal, row.avoid);
        CHECK(path.nodes == direct.nodes);
        CHECK(path.seconds == direct.seconds);
        CHECK(path.length == direct.length);
    }
}

// Criterion R7, the refusal: the corridor is one row of 10 nodes, so each node between its ends
// is the only way.
TEST_CASE("search: an avoid on the only node between the start and the goal gives the empty "
          "path") {
    const MapData map = nav::corridor();
    const NavGraph graph = buildNavGraph(map);
    const int start = nav::nodeAt(graph, 0.0f, 0.0f, 0.0f);
    const int goal = nav::nodeAt(graph, 288.0f, 0.0f, 0.0f);
    const int between = nav::nodeAt(graph, 160.0f, 0.0f, 0.0f);
    REQUIRE(start >= 0);
    REQUIRE(goal >= 0);
    REQUIRE(between >= 0);
    REQUIRE(nav::pathBetween(graph, start, goal).nodes.size() == 10);

    const NavPath path = findNavPath(graph, start, goal, between);
    CHECK(path.nodes.empty());
    CHECK(path.seconds == 0.0f);
    CHECK(path.length == 0.0f);
}
