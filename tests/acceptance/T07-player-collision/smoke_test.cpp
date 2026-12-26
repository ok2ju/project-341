#include <doctest/doctest.h>

#include "players.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <random>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;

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

constexpr std::uint32_t kInputSeed = 1;
constexpr std::uint32_t kMaxHoldTicks = 125;

// Seeded random commands for all 10 slots, as T06 A8: each slot holds one random command for 1 to
// 125 ticks, then draws the next one.
class RandomInput {
  public:
    explicit RandomInput(std::uint32_t seed) : generator(seed) {}

    // The commands of the next tick.
    Commands next() {
        Commands cmds{};
        for (std::size_t slot = 0; slot < cmds.size(); ++slot) {
            if (ticksLeft[slot] == 0) {
                held[slot] = randomCmd();
                ticksLeft[slot] = 1 + raw() % kMaxHoldTicks;
            }
            --ticksLeft[slot];
            cmds[slot] = held[slot];
        }
        return cmds;
    }

  private:
    // std::uniform_real_distribution gives other numbers on another platform. The raw output of
    // std::mt19937 does not.
    std::uint32_t raw() { return static_cast<std::uint32_t>(generator()); }

    // 0 <= unit < 1
    float unit() { return static_cast<float>(static_cast<double>(raw()) / 4294967296.0); }

    // -1, 0 or 1
    float axis() { return static_cast<float>(raw() % 3) - 1.0f; }

    std::uint16_t button(std::uint16_t bit) { return raw() % 2 == 1 ? bit : std::uint16_t{0}; }

    // One draw per statement, so the order of the draws is the same with every compiler.
    UserCmd randomCmd() {
        UserCmd cmd{};
        cmd.yaw = unit() * 360.0f - 180.0f;
        cmd.pitch = unit() * 178.0f - 89.0f;
        cmd.forward = axis();
        cmd.right = axis();
        const std::uint16_t jump = button(kButtonJump);
        const std::uint16_t crouch = button(kButtonCrouch);
        const std::uint16_t walk = button(kButtonWalk);
        cmd.buttons = static_cast<std::uint16_t>(jump | crouch | walk);
        return cmd;
    }

    std::mt19937 generator;
    Commands held{};
    std::array<std::uint32_t, kMaxPlayers> ticksLeft{};
};

struct SmokeRun {
    std::uint64_t hashAtLoad = 0;
    std::vector<std::uint64_t> hashes; // after every 1,000th tick and after the last tick
    BrokenTicks invalid;
    BrokenTicks allocating;
    BrokenTicks overlapping;
    int contactTicks = 0; // ticks on which two players are within kTouchGap of each other
};

// `ticks` ticks of the random input on arena01 with the default config and seed 1.
SmokeRun smokeRun(const MapData &map, int ticks) {
    const MatchConfig config;
    World world;
    loadWorld(world, map, config, 1);
    RandomInput input(kInputSeed);

    SmokeRun run;
    run.hashAtLoad = world.hash();
    run.hashes.reserve(static_cast<std::size_t>(ticks / 1000 + 1));
    for (int tick = 1; tick <= ticks; ++tick) {
        const Commands cmds = input.next();

        // Nothing stands between the two reads but the tick.
        const long before = allocationCount;
        world.tick(cmds);
        const long after = allocationCount;

        run.allocating.add(tick, after != before);
        run.invalid.add(tick, !isValid(world));
        run.overlapping.add(tick, overlapCount(world) > 0);
        run.contactTicks += overlapCount(world, kTouchGap) > 0 ? 1 : 0;
        if (tick % 1000 == 0 || tick == ticks) {
            run.hashes.push_back(world.hash());
        }
    }
    return run;
}

// Criterion A3, the smoke test of milestone 2, and the worries "two players end inside each other"
// and "two equal runs give different hashes".
void checkSmoke(int ticks) {
    const MapData map = arenaMap();

    // The counter works: a direct call of operator new raises it.
    const long before = allocationCount;
    ::operator delete(::operator new(16));
    REQUIRE(allocationCount == before + 1);

    const SmokeRun first = smokeRun(map, ticks);
    const SmokeRun second = smokeRun(map, ticks);

    CAPTURE(first.invalid.firstTick);
    CHECK(first.invalid.count == 0);
    CAPTURE(first.overlapping.firstTick);
    CHECK(first.overlapping.count == 0);
    CAPTURE(first.allocating.firstTick);
    CHECK(first.allocating.count == 0);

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

    // The input does move the players, and it does bring them together.
    CHECK(first.hashes.back() != first.hashAtLoad);
    CHECK(first.contactTicks > 0);
}

} // namespace

TEST_CASE("smoke: 5000 ticks of random input for 10 players stay valid and apart and repeat") {
    checkSmoke(5'000);
}

// The suite `slow` runs in release only (choice 3 of plan.md).
TEST_CASE("smoke: 100000 ticks of random input for 10 players stay valid and apart and repeat" *
          doctest::test_suite("slow")) {
    checkSmoke(100'000);
}
