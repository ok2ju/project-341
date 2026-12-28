#include <doctest/doctest.h>

#include "bots/nav_graph.h"
#include "map/map.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "acceptance/T06-player-movement/movement.h"
#include "nav.h"

#include <glm/glm.hpp>

#include <span>
#include <string>
#include <vector>

using namespace p341;
using namespace nav;

namespace {

// Ten seconds. plan.md: the generation stops its own simulation after as many ticks.
const int kRestTicks = 1250;

} // namespace

// Criterion R3 (PLAN 9: simulate the jump pad. PLAN 7: the player lands on the north shelf and
// comes to rest on it with no input, from the west, south and east sides of the pad) and the
// worries "a node on the pad keeps walk links" and "the pad link lands beside the shelf". The pad
// of arena01 is X -64 to 64, Y 1408 to 1536.
TEST_CASE("jump pad: each node on the pad of arena01 has one link and it goes to the north shelf "
          "where a player comes to rest") {
    const MapData &map = arena();
    const NavGraph &graph = arenaGraph();
    REQUIRE(map.pushTriggers.size() == 1);
    const int shelf = brushWith(map, kNorthShelf);
    REQUIRE(shelf >= 0);
    const std::vector<int> onShelf = nodesOn(map, graph, shelf);
    REQUIRE_FALSE(onShelf.empty());
    const std::vector<int> onPad = nodesIn(graph, map.pushTriggers.front().volume);
    REQUIRE_FALSE(onPad.empty());

    // A node on the pad has its jump pad link and nothing else. No other node has such a link.
    Faults faults;
    for (int node = 0; node < nodeCount(graph); ++node) {
        const std::span<const NavLink> links = navLinks(graph, node);
        const std::string name =
            "node " + std::to_string(node) + " at " + text(originOf(graph, node));
        if (!contains(onPad, node)) {
            for (const NavLink &link : links) {
                if (link.kind == NavLinkKind::JumpPad) {
                    faults.add(name + " is not on the pad and has a jump pad link");
                }
            }
            continue;
        }
        if (links.size() != 1 || links.front().kind != NavLinkKind::JumpPad) {
            faults.add(name + " is on the pad and has " + std::to_string(links.size()) +
                       " links, or a link of another kind");
        } else if (!contains(onShelf, links.front().to)) {
            faults.add("the link of " + name + " does not end on the north shelf");
        } else if (!(links.front().seconds > 0.0f)) {
            faults.add("the cost of the link of " + name + " is not above 0");
        }
    }
    CHECK_MESSAGE(faults.count == 0, faults.report());

    // A node beside the pad walks on.
    const int beside = nodeAt(graph, -96.0f, 1472.0f, 0.0f);
    REQUIRE(beside >= 0);
    REQUIRE_FALSE(contains(onPad, beside));
    CHECK(navLinks(graph, beside).size() > 1);

    // The simulation of the game agrees with the link, from each open side of the pad.
    struct Row {
        std::string name;
        float x, y;
    };
    const std::vector<Row> rows = {
        {"west", -64.0f, 1472.0f},
        {"south", 0.0f, 1408.0f},
        {"east", 64.0f, 1472.0f},
    };
    World world;
    movement::loadWorld(world, map, neutralMatchConfig());
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const int node = nodeAt(graph, row.x, row.y, 0.0f);
        REQUIRE(node >= 0);
        REQUIRE(contains(onPad, node));
        const std::span<const NavLink> links = navLinks(graph, node);
        REQUIRE(links.size() == 1);
        REQUIRE(isNode(graph, links.front().to));
        const glm::vec3 target = originOf(graph, links.front().to);

        movement::placeOnGround(world, originOf(graph, node));
        for (int tick = 0; tick < kRestTicks; ++tick) {
            movement::advance(world, movement::idleCmd());
        }
        const PlayerState &end = movement::playerOf(world);
        INFO(movement::text(end) << ", link target " << text(target));
        CHECK(end.grounded);
        CHECK(glm::length(end.velocity) <= movement::kSpeedTolerance);
        CHECK(glm::distance(end.origin, target) <= kNavCellSize);
    }
}
