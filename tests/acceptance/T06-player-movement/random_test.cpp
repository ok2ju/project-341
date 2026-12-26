#include <doctest/doctest.h>

#include "movement.h"
#include "random_input.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <vector>

using namespace p341;
using namespace movement;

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

namespace {

struct RandomRun {
    std::uint64_t hashAtLoad = 0;
    std::vector<std::uint64_t> hashes; // after every 1,000th tick and after the last tick
    int invalidTicks = 0;
    int firstInvalidTick = 0;
    int allocatingTicks = 0;
    int firstAllocatingTick = 0;
    int jumps = 0;
};

// `ticks` ticks of the random input on arena01 with the neutral config and seed 1.
RandomRun randomRun(const MapData &map, int ticks) {
    World world;
    loadWorld(world, map, neutralMatchConfig(), 1);
    RandomInput input(kInputSeed);

    RandomRun run;
    run.hashAtLoad = world.hash();
    run.hashes.reserve(static_cast<std::size_t>(ticks / 1000 + 1));
    for (int tick = 1; tick <= ticks; ++tick) {
        const Commands cmds = input.next();

        // Nothing stands between the two reads but the tick.
        const long before = allocationCount;
        world.tick(cmds);
        const long after = allocationCount;

        if (after != before) {
            run.firstAllocatingTick = run.allocatingTicks == 0 ? tick : run.firstAllocatingTick;
            ++run.allocatingTicks;
        }
        if (!isValid(world)) {
            run.firstInvalidTick = run.invalidTicks == 0 ? tick : run.firstInvalidTick;
            ++run.invalidTicks;
        }
        run.jumps += eventCount(world, EventType::Jump, 0) + eventCount(world, EventType::Jump, 5);
        if (tick % 1000 == 0 || tick == ticks) {
            run.hashes.push_back(world.hash());
        }
    }
    return run;
}

// Criterion A8 and the worry "two equal runs give different hashes".
void checkRandomInput(int ticks) {
    const MapData map = arenaMap();

    // The counter works: a direct call of operator new raises it.
    const long before = allocationCount;
    ::operator delete(::operator new(16));
    REQUIRE(allocationCount == before + 1);

    const RandomRun first = randomRun(map, ticks);
    const RandomRun second = randomRun(map, ticks);

    CAPTURE(first.firstInvalidTick);
    CHECK(first.invalidTicks == 0);
    CAPTURE(first.firstAllocatingTick);
    CHECK(first.allocatingTicks == 0);

    REQUIRE(first.hashes.size() == second.hashes.size());
    std::size_t firstDifference = first.hashes.size();
    for (std::size_t i = first.hashes.size(); i-- > 0;) {
        if (first.hashes[i] != second.hashes[i]) {
            firstDifference = i;
        }
    }
    CAPTURE(firstDifference); // an index of `hashes`
    CHECK(firstDifference == first.hashes.size());
    CHECK(second.hashAtLoad == first.hashAtLoad);

    // The input does move the players.
    CHECK(first.hashes.back() != first.hashAtLoad);
    CHECK(first.jumps > 0);
}

} // namespace

TEST_CASE("random: 5000 ticks of random input stay valid and repeat and allocate nothing") {
    checkRandomInput(5'000);
}

// The suite `slow` runs in release only (choice 3 of plan.md).
TEST_CASE("random: 100000 ticks of random input stay valid and repeat and allocate nothing" *
          doctest::test_suite("slow")) {
    checkRandomInput(100'000);
}

// Criterion A9: a world keeps nothing outside its state (ADR 6.5), so a restored state goes on as
// the run it came from. The second world starts from another seed, and the restore replaces it.
TEST_CASE("random: a restored state replays to the hash of the first run after every tick") {
    const int ticks = 500;
    const int restoreTick = 200;
    const MapData map = arenaMap();
    const MatchConfig config = neutralMatchConfig();

    World first;
    loadWorld(first, map, config, 1);
    RandomInput input(kInputSeed);
    std::vector<Commands> commands;    // commands[i] belongs to tick i + 1
    std::vector<std::uint64_t> hashes; // hashes[i] is the hash after tick i + 1
    WorldState kept = first.state();
    for (int tick = 1; tick <= ticks; ++tick) {
        commands.push_back(input.next());
        first.tick(commands.back());
        hashes.push_back(first.hash());
        if (tick == restoreTick) {
            kept = first.state();
        }
    }
    const auto hashAfter = [&hashes](int tick) {
        return hashes[static_cast<std::size_t>(tick - 1)];
    };
    // The players move after the restore tick, so the replay has something to repeat.
    REQUIRE(hashAfter(ticks) != hashAfter(restoreTick));

    World second;
    loadWorld(second, map, config, 2);
    second.restoreState(kept);
    CHECK(second.hash() == hashAfter(restoreTick));

    int differences = 0;
    int firstDifferentTick = 0;
    for (int tick = restoreTick + 1; tick <= ticks; ++tick) {
        second.tick(commands[static_cast<std::size_t>(tick - 1)]);
        if (second.hash() != hashAfter(tick)) {
            firstDifferentTick = differences == 0 ? tick : firstDifferentTick;
            ++differences;
        }
    }
    CAPTURE(firstDifferentTick);
    CHECK(differences == 0);
}
