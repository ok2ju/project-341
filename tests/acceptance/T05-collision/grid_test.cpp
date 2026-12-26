#include <doctest/doctest.h>

#include "map/map.h"
#include "sim/trace.h"

#include "collision_maps.h"
#include "random_traces.h"

#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <new>
#include <vector>

using namespace p341;
using namespace collision;

// PLAN 11: this program replaces global `operator new` with a counting version. Every form that
// can reach `operator delete` below is replaced, so AddressSanitizer sees matching pairs.
namespace {

std::atomic<long> allocationCount{0};

void *countedAlloc(std::size_t size) noexcept {
    ++allocationCount;
    return std::malloc(size == 0 ? 1 : size);
}

void *countedAllocOrThrow(std::size_t size) {
    void *memory = countedAlloc(size);
    if (memory == nullptr) {
        throw std::bad_alloc();
    }
    return memory;
}

} // namespace

void *operator new(std::size_t size) { return countedAllocOrThrow(size); }
void *operator new[](std::size_t size) { return countedAllocOrThrow(size); }
void *operator new(std::size_t size, const std::nothrow_t & /*tag*/) noexcept {
    return countedAlloc(size);
}
void *operator new[](std::size_t size, const std::nothrow_t & /*tag*/) noexcept {
    return countedAlloc(size);
}
void operator delete(void *memory) noexcept { std::free(memory); }
void operator delete[](void *memory) noexcept { std::free(memory); }
void operator delete(void *memory, std::size_t /*size*/) noexcept { std::free(memory); }
void operator delete[](void *memory, std::size_t /*size*/) noexcept { std::free(memory); }
void operator delete(void *memory, const std::nothrow_t & /*tag*/) noexcept { std::free(memory); }
void operator delete[](void *memory, const std::nothrow_t & /*tag*/) noexcept { std::free(memory); }

// Criterion A3 and the third worry.
TEST_CASE("grid: 100000 random traces give the same result as a test of every brush") {
    const MapData map = arenaMap();
    const std::vector<TraceInput> traces = randomTraces(map, kGridTraceCount);

    int hits = 0;
    int startsInside = 0;
    int differences = 0;
    for (std::size_t i = 0; i < traces.size(); ++i) {
        const TraceInput &in = traces[i];
        const Trace grid = traceBox(map, in.from, in.to, in.mins, in.maxs);
        const Trace all = traceBoxBruteForce(map, in.from, in.to, in.mins, in.maxs);
        if (all.startSolid) {
            ++startsInside;
        } else if (all.brush >= 0) {
            ++hits;
        }
        if (!isSame(grid, all)) {
            ++differences;
            if (differences <= 5) {
                MESSAGE("trace ", i, " from ", vec(in.from), " to ", vec(in.to), " mins ",
                        vec(in.mins), "\n  grid:        ", text(grid),
                        "\n  every brush: ", text(all));
            }
        }
    }
    CHECK(differences == 0);
    // The traces are useful only when many of them meet a brush.
    CHECK(hits >= 10'000);
    CHECK(startsInside >= 1'000);
}

// Criterion R9.
TEST_CASE("grid: a trace allocates no heap memory") {
    const MapData map = arenaMap();
    const std::vector<TraceInput> traces = randomTraces(map, 1'000);

    // The counter works: a direct call of operator new raises it.
    const long before = allocationCount;
    ::operator delete(::operator new(16));
    REQUIRE(allocationCount == before + 1);

    int hits = 0;
    const long start = allocationCount;
    for (const TraceInput &in : traces) {
        const Trace trace = traceBox(map, in.from, in.to, in.mins, in.maxs);
        hits += trace.brush >= 0 ? 1 : 0;
    }
    const long end = allocationCount;
    CHECK(end - start == 0);
    CHECK(hits >= 100);
}
