#include <doctest/doctest.h>

#include "app/match.h"
#include "app/nav_lines.h"
#include "app/options.h"
#include "bots/nav_graph.h"
#include "map/map.h"
#include "render/debug_lines.h"

#include "nav.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace nav;

namespace {

const std::uint64_t kSeed = 341;

glm::vec3 colorOf(NavLinkKind kind) {
    switch (kind) {
    case NavLinkKind::Walk:
        return kNavWalkColor;
    case NavLinkKind::Jump:
        return kNavJumpColor;
    case NavLinkKind::Drop:
        return kNavDropColor;
    case NavLinkKind::JumpPad:
        return kNavJumpPadColor;
    }
    return glm::vec3(-1.0f);
}

} // namespace

// Criterion R7 (ticket Do: debug drawing). The room has a link of each kind: floor, a block 40
// high and a jump pad.
TEST_CASE("debug lines: navLines gives one line for each link in the colour of its kind") {
    const MapData map = kindsRoom();
    const NavGraph graph = buildNavGraph(map);
    REQUIRE_FALSE(graph.links.empty());

    const std::vector<DebugLine> lines = navLines(graph);
    REQUIRE(lines.size() == graph.links.size());

    Faults faults;
    std::array<int, 4> kinds{};
    for (const NavNode &node : graph.nodes) {
        REQUIRE(node.firstLink >= 0);
        REQUIRE(node.linkCount >= 0);
        const auto first = static_cast<std::size_t>(node.firstLink);
        const std::size_t end = first + static_cast<std::size_t>(node.linkCount);
        REQUIRE(end <= graph.links.size());
        for (std::size_t i = first; i < end; ++i) {
            const NavLink &link = graph.links[i];
            REQUIRE(isNode(graph, link.to));
            ++kinds[static_cast<std::size_t>(link.kind)];
            if (lines[i].from != node.origin || lines[i].to != originOf(graph, link.to) ||
                lines[i].color != colorOf(link.kind)) {
                faults.add("line " + std::to_string(i) + " of a " + kindName(link.kind) + " link");
            }
        }
    }
    CHECK_MESSAGE(faults.count == 0, faults.report());
    for (const int count : kinds) {
        CHECK(count > 0); // the room gave the lines a link of each kind
    }

    const std::array<glm::vec3, 4> colors = {kNavWalkColor, kNavJumpColor, kNavDropColor,
                                             kNavJumpPadColor};
    for (std::size_t a = 0; a < colors.size(); ++a) {
        for (std::size_t b = a + 1; b < colors.size(); ++b) {
            CAPTURE(a);
            CAPTURE(b);
            CHECK(colors[a] != colors[b]);
        }
    }
}

// Criterion R7 (ADR 9 rule 7 and ADR 11: app owns the graph and builds it at the match start).
// boost01 is small. It has no zone, so the match is solo: plan.md, choice 7, builds the graph for
// such a match too.
TEST_CASE("debug lines: the graph of a started match equals buildNavGraph of its map") {
    Options options;
    options.map = "boost01";
    options.solo = true;
    Match match;
    REQUIRE(match.start(options, P341_ASSET_DIR, kSeed).ok);

    const NavGraph expected = buildNavGraph(match.world().map());
    REQUIRE_FALSE(expected.nodes.empty());
    REQUIRE_FALSE(expected.links.empty());
    CHECK(difference(match.navGraph(), expected) == "");
}
