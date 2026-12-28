#include <doctest/doctest.h>

#include "bots/nav_graph.h"
#include "map/map.h"
#include "sim/match_config.h"

#include "nav.h"

#include <glm/glm.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <string>
#include <vector>

using namespace p341;
using namespace nav;

namespace {

float column(int index) { return kNavCellSize * static_cast<float>(index); }

// The node of the column (x, y) of a fixture room, on the floor of height 0.
int floorNode(const NavGraph &graph, int x, int y) {
    const int node = nodeAt(graph, column(x), column(y), 0.0f);
    INFO("column " << x << ", " << y);
    REQUIRE(node >= 0);
    return node;
}

} // namespace

// Criterion A2 and the worries "a link check traces a ray and not the player box" and "the link
// check passes because the graph has no links". The loop also holds the link rules of plan.md
// that need no fixture: the span of navLinks, the target, the cost, the neighbour columns and the
// kind for the height difference.
TEST_CASE("links: no walk or jump or drop link of arena01 passes through a solid") {
    const MapData &map = arena();
    const NavGraph &graph = arenaGraph();
    REQUIRE_FALSE(graph.links.empty());

    Faults faults;
    std::array<int, 4> checked{};
    for (int node = 0; node < nodeCount(graph); ++node) {
        const NavNode &from = graph.nodes[static_cast<std::size_t>(node)];
        const std::span<const NavLink> links = navLinks(graph, node);
        const std::string name = "node " + std::to_string(node) + " at " + text(from.origin);
        if (from.firstLink < 0 || from.linkCount < 0 ||
            links.data() != graph.links.data() + from.firstLink ||
            links.size() != static_cast<std::size_t>(from.linkCount)) {
            faults.add("navLinks of " + name + " is not its part of links");
            continue;
        }
        for (const NavLink &link : links) {
            if (!isNode(graph, link.to) || link.to == node) {
                faults.add("a link of " + name + " goes to node " + std::to_string(link.to));
                continue;
            }
            const glm::vec3 to = originOf(graph, link.to);
            const std::string linkName =
                std::string(kindName(link.kind)) + " link from " + name + " to " + text(to);
            if (!(link.seconds > 0.0f)) {
                faults.add("the cost is not above 0: " + linkName);
            }
            if (link.kind == NavLinkKind::JumpPad) {
                continue; // pad_test.cpp
            }
            ++checked[static_cast<std::size_t>(link.kind)];

            const float dx = std::abs(to.x - from.origin.x);
            const float dy = std::abs(to.y - from.origin.y);
            const bool neighbour = (dx == 0.0f || dx == kNavCellSize) &&
                                   (dy == 0.0f || dy == kNavCellSize) && (dx + dy > 0.0f);
            if (!neighbour) {
                faults.add("not a neighbour column: " + linkName);
            }
            if (kindForRise(to.z - from.origin.z) != kindName(link.kind)) {
                faults.add("the wrong kind for the height difference: " + linkName);
            }
            if (!isFreeLink(map, from.origin, to)) {
                faults.add("through a solid: " + linkName);
            }
            if (link.kind == NavLinkKind::Walk &&
                !isNear(link.seconds, glm::distance(from.origin, to) / MoveTuning{}.maxSpeed,
                        kTimeTolerance)) {
                faults.add("the cost is not distance / maxSpeed: " + linkName);
            }
        }
    }
    CHECK_MESSAGE(faults.count == 0, faults.report());

    // The checks ran on links of each kind: the floor, the crates 40 high and the catwalks.
    CHECK(checked[static_cast<std::size_t>(NavLinkKind::Walk)] > nodeCount(graph));
    CHECK(checked[static_cast<std::size_t>(NavLinkKind::Jump)] > 0);
    CHECK(checked[static_cast<std::size_t>(NavLinkKind::Drop)] > 0);
}

// Criterion A2, the contrast. The wall is 1 unit thick and stands in the gap of 2 units between
// the player boxes of the columns X 0 and X 32, so both nodes exist in both rows.
TEST_CASE("links: a thin wall between two floor nodes removes their link (table: 2 rows)") {
    struct Row {
        std::string name;
        bool wall;
        const char *kind;
    };
    const std::vector<Row> rows = {
        {"wall", true, "none"},
        {"no wall", false, "walk"},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const MapData map = squareRoom(
            128.0f, row.wall ? movement::box({15.5f, -112.0f, 0.0f}, {16.5f, 112.0f, 128.0f}) : "");
        const NavGraph graph = buildNavGraph(map);
        const int west = floorNode(graph, 0, 0);
        const int east = floorNode(graph, 1, 0);
        CHECK(kindBetween(graph, west, east) == row.kind);
        CHECK(kindBetween(graph, east, west) == row.kind);
        // The diagonals across the wall go the same way.
        CHECK(kindBetween(graph, west, floorNode(graph, 1, 1)) == row.kind);
        CHECK(kindBetween(graph, floorNode(graph, 1, -1), west) == row.kind);
    }
}

// Criterion R2 (PLAN 9: each position has 8 neighbours).
TEST_CASE("links: a node on open floor has a walk link to each of its 8 neighbours") {
    const MapData map = pillarRoom();
    const NavGraph graph = buildNavGraph(map);
    const int centre = floorNode(graph, -2, -2);

    CHECK(navLinks(graph, centre).size() == 8);
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            if (x == 0 && y == 0) {
                continue;
            }
            CAPTURE(x);
            CAPTURE(y);
            const int neighbour = floorNode(graph, -2 + x, -2 + y);
            const NavLink *link = linkBetween(graph, centre, neighbour);
            REQUIRE(link != nullptr);
            CHECK(link->kind == NavLinkKind::Walk);
            const float distance =
                glm::distance(originOf(graph, centre), originOf(graph, neighbour));
            CHECK(isNear(link->seconds, distance / MoveTuning{}.maxSpeed, kTimeTolerance));
        }
    }
}

// Criterion R2 and the worry "a diagonal link cuts a corner". The pillar stands on the column
// (0, 0). The line between two of its side neighbours misses the pillar by 11 units, and the
// player box does not: a link check with a ray keeps these four links.
TEST_CASE("links: a pillar at a corner removes the diagonal link past it") {
    const MapData map = pillarRoom();
    const NavGraph graph = buildNavGraph(map);
    const int west = floorNode(graph, -1, 0);
    const int north = floorNode(graph, 0, 1);
    const int east = floorNode(graph, 1, 0);
    const int south = floorNode(graph, 0, -1);

    const std::array<std::array<int, 2>, 4> corners = {
        {{west, north}, {north, east}, {east, south}, {south, west}}};
    for (const std::array<int, 2> &corner : corners) {
        CAPTURE(corner[0]);
        CAPTURE(corner[1]);
        CHECK(kindBetween(graph, corner[0], corner[1]) == "none");
        CHECK(kindBetween(graph, corner[1], corner[0]) == "none");
    }
    // The contrast: a straight link beside the pillar, and a diagonal link away from it.
    CHECK(kindBetween(graph, west, floorNode(graph, -1, 1)) == "walk");
    CHECK(kindBetween(graph, west, floorNode(graph, -2, 1)) == "walk");
    CHECK(kindBetween(graph, floorNode(graph, -2, 1), west) == "walk");
}

// Criterion R2 (PLAN 9: walk up to 18 up, jump up to 45 up, drop up to 400 down) and the worry "a
// step of 18 gives a jump or 45 gives no link or 400 gives no drop". The low node stands on the
// floor and the high node on a block of the height of the row.
TEST_CASE("links: the height of a step decides the kind of the link up and down (table: 6 rows)") {
    const float step = MoveTuning{}.stepHeight;
    struct Row {
        float height;
        const char *up;
        const char *down;
    };
    const std::vector<Row> rows = {
        {step, "walk", "walk"},           {step + 1.0f, "jump", "drop"},
        {kNavJumpHeight, "jump", "drop"}, {kNavJumpHeight + 1.0f, "none", "drop"},
        {kNavDropHeight, "none", "drop"}, {kNavDropHeight + 1.0f, "none", "none"},
    };
    for (const Row &row : rows) {
        CAPTURE(row.height);
        const MapData map = stepRoom(row.height);
        const NavGraph graph = buildNavGraph(map);
        const int low = floorNode(graph, 0, 0);
        const int high = nodeAt(graph, column(1), 0.0f, row.height);
        REQUIRE(high >= 0);
        CHECK(kindBetween(graph, low, high) == row.up);
        CHECK(kindBetween(graph, high, low) == row.down);
    }
}
