#include <doctest/doctest.h>

#include "app/match.h"
#include "app/options.h"
#include "bots/nav_graph.h"
#include "map/map.h"

#include "acceptance/T18-navigation/nav.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace p341;

// The rules of the navigation graph that no acceptance test of T18 covers.

namespace {

// A closed room with a floor of `size` x `size` units.
std::string roomText(float size) {
    const float half = size / 2.0f;
    return movement::entity("worldspawn", "",
                            nav::shell({-half, -half, 0.0f}, {half, half, 128.0f}));
}

} // namespace

// Decision 332. The target is straight above the pad, so the pad throws the player back onto
// itself for ever.
TEST_CASE("nav graph: a jump pad on which the player never comes to rest gives no link") {
    const MapData map =
        nav::roomMap({-112.0f, -112.0f, 0.0f}, {112.0f, 112.0f, 256.0f}, "",
                     movement::jumpPad({-48.0f, -48.0f, 0.0f}, {48.0f, 48.0f, 8.0f}, {0, 0, 88}));
    const NavGraph graph = buildNavGraph(map);
    REQUIRE(map.pushTriggers.size() == 1);
    const std::vector<int> onPad = nav::nodesIn(graph, map.pushTriggers.front().volume);
    REQUIRE(onPad.size() == 9);
    for (const int node : onPad) {
        CAPTURE(node);
        CHECK(navLinks(graph, node).empty());
    }
    // A node beside the pad walks on, also onto the pad.
    const int beside = nav::nodeAt(graph, 64.0f, 0.0f, 0.0f);
    REQUIRE(beside >= 0);
    CHECK(navLinks(graph, beside).size() == 8);
}

// Decision 345.
TEST_CASE("nav graph: a match refuses a map with more grid columns than the limit") {
    CHECK(navColumnCount(nav::squareRoom(128.0f)) == 7 * 7);
    CHECK(navColumnCount(nav::arena()) < kMaxNavColumns);

    // ctest runs each build in a folder of its own, so two builds do not share the file.
    const std::filesystem::path assets = std::filesystem::current_path() / "nav_test_assets";
    std::filesystem::create_directories(assets / "maps");
    std::ofstream(assets / "maps" / "huge.map") << roomText(40000.0f);
    Options options;
    options.map = "huge";
    options.solo = true;
    Match match;
    const std::u8string assetDir = assets.u8string();
    const MatchStart start = match.start(options, std::string(assetDir.begin(), assetDir.end()), 1);
    std::filesystem::remove_all(assets);
    CHECK_FALSE(start.ok);
    CHECK(start.message.find("too large for the navigation graph") != std::string::npos);
    CHECK(match.navGraph().nodes.empty());
}

// Decision 362. The nearest node and the path pass no node of the list. The start and the goal of a
// path stay allowed.
TEST_CASE("nav graph: a search goes around every node of a list") {
    const MapData map = nav::squareRoom(128.0f);
    const NavGraph graph = buildNavGraph(map);
    const int from = nav::nodeAt(graph, -32.0f, 0.0f, 0.0f);
    const int to = nav::nodeAt(graph, 32.0f, 0.0f, 0.0f);
    REQUIRE(from >= 0);
    REQUIRE(to >= 0);
    std::vector<int> avoid;
    for (const float y : {-32.0f, 0.0f, 32.0f}) {
        avoid.push_back(nav::nodeAt(graph, 0.0f, y, 0.0f));
    }
    const NavPath path = findNavPath(graph, from, to, avoid);
    REQUIRE_FALSE(path.nodes.empty());
    for (const int node : avoid) {
        CHECK_FALSE(nav::contains(path.nodes, node));
    }
    CHECK(path.seconds > findNavPath(graph, from, to).seconds);

    const std::vector<int> ends = {from, to};
    CHECK(findNavPath(graph, from, to, ends).nodes == findNavPath(graph, from, to).nodes);

    const int nearest = nearestNavNode(graph, nav::originOf(graph, from), ends);
    CHECK(nearest >= 0);
    CHECK_FALSE(nav::contains(ends, nearest));
}
