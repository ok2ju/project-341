#include <doctest/doctest.h>

#include "weapons.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <span>
#include <string>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace rounds;
using namespace shots;
using namespace weapons;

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

// What run 1 left after one tick.
struct TickRecord {
    WorldState state;
    std::uint64_t hash = 0;
    std::vector<GameEvent> events;
};

TickRecord recordOf(const World &world) {
    return {world.state(), world.hash(), {world.events().begin(), world.events().end()}};
}

bool sameEvent(const GameEvent &a, const GameEvent &b) {
    return a.type == b.type && a.player == b.player && a.other == b.other && a.param == b.param &&
           a.zone == b.zone && a.amount == b.amount && a.pos == b.pos && a.pos2 == b.pos2;
}

bool sameEvents(std::span<const GameEvent> a, const std::vector<GameEvent> &b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (!sameEvent(a[i], b[i])) {
            return false;
        }
    }
    return true;
}

bool hasShot(const TickRecord &record) {
    for (const GameEvent &event : record.events) {
        if (event.type == EventType::WeaponFire && event.player == kShooter) {
            return true;
        }
    }
    return false;
}

const PlayerState &shooterOf(const TickRecord &record) {
    return record.state.players[static_cast<std::size_t>(kShooter)];
}

} // namespace

// Criterion R4 (ADR 8 rules 3 and 7). Run 1 holds fire with 2 shots in the magazine: a shot on
// tick 1 and on tick 1 + I, the start of the reload on tick 2 + I, its end and the next shot on
// tick 2 + I + R, and 2 x I ticks more. No tick allocates. A second world, which has fired before,
// restores a copy of run 1 and must go on exactly as run 1 did.
TEST_CASE("memory: a shot and a reload allocate nothing and keep nothing outside the state "
          "(table: 3 copy points)") {
    const WeaponRow weapon = baseRow();
    const int interval = weapon.fireInterval;
    const int reloadTicks = weapon.reloadTicks;
    const int startTick = 2 + interval;
    const int endTick = startTick + reloadTicks;
    const int nextTicks = 2 * interval;
    const MapData map = arena();
    const MatchConfig config = neutralMatchConfig();
    Commands cmds{};
    cmds[static_cast<std::size_t>(kShooter)] = wallFire();

    // The counter works: a direct call of operator new raises it.
    const long counted = allocationCount.load();
    ::operator delete(::operator new(16));
    REQUIRE(allocationCount.load() == counted + 1);

    // Run 1. `run[t]` is what tick `t` left, and `run[0]` is the restored state.
    World first;
    startPlaying(first, map, config);
    setAmmo(first, kShooter, 2, weapon.reserve);
    std::vector<TickRecord> run;
    run.push_back(recordOf(first));
    BrokenTicks allocating;
    for (int tick = 1; tick <= endTick + nextTicks; ++tick) {
        // Nothing stands between the two reads but the tick.
        const long before = allocationCount.load();
        first.tick(cmds);
        const long after = allocationCount.load();
        allocating.add(tick, after != before);
        run.push_back(recordOf(first));
    }
    const auto at = [&run](int tick) -> const TickRecord & {
        return run[static_cast<std::size_t>(tick)];
    };
    REQUIRE(hasShot(at(1)));
    REQUIRE(hasShot(at(1 + interval)));
    REQUIRE(shooterOf(at(1 + interval)).magazine[0] == 0);
    REQUIRE(shooterOf(at(startTick)).reloadTimer == reloadTicks);
    REQUIRE(shooterOf(at(endTick - 1)).reloadTimer == 1);
    REQUIRE(hasShot(at(endTick)));
    REQUIRE(shooterOf(at(endTick)).magazine[0] == weapon.magazine - 1);

    CAPTURE(allocating.firstTick);
    CHECK(allocating.count == 0);

    struct Row {
        std::string name;
        int tick; // the copy is the state after this tick of run 1
    };
    const std::vector<Row> rows = {
        {"after a shot tick", 1},
        {"in the middle of the reload", startTick + reloadTicks / 2},
        {"after the tick that ends the reload", endTick},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World second;
        loadWorld(second, map, config);
        for (int tick = 1; tick <= 3; ++tick) {
            second.tick(cmds);
        }
        second.restoreState(at(row.tick).state);

        BrokenTicks differing;
        for (int tick = row.tick + 1; tick <= row.tick + nextTicks; ++tick) {
            second.tick(cmds);
            differing.add(tick, second.hash() != at(tick).hash ||
                                    !sameEvents(second.events(), at(tick).events));
        }
        CAPTURE(differing.firstTick);
        CHECK(differing.count == 0);
    }
}
