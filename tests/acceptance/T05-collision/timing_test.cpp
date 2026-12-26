#include <doctest/doctest.h>

#include "map/map.h"
#include "sim/trace.h"

#include "collision_maps.h"
#include "random_traces.h"

#include <chrono>
#include <cstdio>
#include <vector>

using namespace p341;
using namespace collision;

// Criterion A4, the [manual] timing check. It passes on the printed line, not on exit 0 (decision
// 174). Only the preset `timing` runs it, in release on the development Mac.
TEST_CASE("timing: the average trace takes under 5 microseconds" * doctest::test_suite("timing")) {
    const MapData map = arenaMap();
    const std::vector<TraceInput> traces = randomTraces(map, kGridTraceCount);

    int hits = 0;
    const auto start = std::chrono::steady_clock::now();
    for (const TraceInput &in : traces) {
        hits += traceBox(map, in.from, in.to, in.mins, in.maxs).brush >= 0 ? 1 : 0;
    }
    const std::chrono::duration<double, std::micro> total =
        std::chrono::steady_clock::now() - start;
    const double average = total.count() / static_cast<double>(traces.size());

    std::printf("average_trace_us=%.3f\n", average);
    CHECK(hits >= 10'000); // the loop did real work
    CHECK(average < 5.0);
}
