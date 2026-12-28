#include <doctest/doctest.h>

#include "bots/nav_graph.h"
#include "map/map.h"

#include "nav.h"

#include <chrono>
#include <cstddef>
#include <cstdio>

using namespace p341;
using namespace nav;

// Criterion A5, the [manual] timing check, and the worry "the timing case times the debug build or
// builds the graph inside the timed loop". Each case passes on its printed line, not on exit 0
// (decision 174). Only the preset `timing` runs them, in release on the development Mac.

namespace {

const double kGenerationLimitSeconds = 2.0; // PLAN 12, T18
const double kSearchLimitMs = 0.4;          // PLAN 9 [tune]
const int kSearchCount = 1000;

// A build with assertions is not the build that the limits are for.
#ifdef NDEBUG
const bool kReleaseBuild = true;
#else
const bool kReleaseBuild = false;
#endif

} // namespace

TEST_CASE("timing: the graph of arena01 is generated in under 2 seconds" *
          doctest::test_suite("timing")) {
    REQUIRE(kReleaseBuild);
    const MapData map = movement::arenaMap(); // loaded before the clock starts

    const auto start = std::chrono::steady_clock::now();
    const NavGraph graph = buildNavGraph(map);
    const std::chrono::duration<double> total = std::chrono::steady_clock::now() - start;

    std::printf("nav_generation_s=%.3f\n", total.count());
    CHECK_FALSE(graph.nodes.empty()); // the call did real work
    CHECK_FALSE(graph.links.empty());
    CHECK(total.count() < kGenerationLimitSeconds);
}

TEST_CASE("timing: the search between the two spawn points with index 0 takes under 0.4 ms" *
          doctest::test_suite("timing")) {
    REQUIRE(kReleaseBuild);
    const MapData &map = arena();
    const NavGraph &graph = arenaGraph(); // built before the clock starts
    const int from = spawnNode(map, graph, 0, 0);
    const int to = spawnNode(map, graph, 1, 0);
    const std::size_t steps = pathBetween(graph, from, to).nodes.size();

    std::size_t found = 0;
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < kSearchCount; ++i) {
        found += findNavPath(graph, from, to).nodes.size();
    }
    const std::chrono::duration<double, std::milli> total =
        std::chrono::steady_clock::now() - start;
    const double average = total.count() / kSearchCount;

    std::printf("nav_search_ms=%.4f\n", average);
    CHECK(found == steps * static_cast<std::size_t>(kSearchCount)); // each call found the path
    CHECK(average < kSearchLimitMs);
}
