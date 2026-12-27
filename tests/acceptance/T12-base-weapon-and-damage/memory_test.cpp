#include <doctest/doctest.h>

#include "shots.h"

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

namespace {

// Test inputs: `roundEndTicks`, and how far a run goes into round 2.
const int kRoundEndTicks = 2;
const int kTicksIntoRound2 = 5;

MatchConfig memoryConfig() {
    MatchConfig config = neutralMatchConfig();
    config.roundEndTicks = kRoundEndTicks;
    return config;
}

// The world before its first tick, with the two players 256 units apart. The recoil lifts each shot
// of held fire, and at this distance the first three shots still hit the head box. So slot 0, which
// fires first, wins with every seed.
void loadDuel(World &world, const MapData &map, const MatchConfig &config) {
    loadWorld(world, map, config);
    placeDuel(world);
}

// Both players hold fire at each other, on every tick. The level view of each meets the head box of
// the other.
Commands duelCmds() {
    Commands cmds{};
    cmds[static_cast<std::size_t>(kShooter)] = fireAlong(0.0f);
    cmds[static_cast<std::size_t>(kTarget)] = fireAlong(180.0f);
    return cmds;
}

// More ticks than any kill takes: a shot deals at least 1 point of damage.
int mostTicks() { return kFullHealth * baseRow().fireInterval + 1; }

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

} // namespace

// Criterion R8 (ADR 8 rule 3): shots, hits, the kill, the round end and the next round start
// allocate nothing. The run goes from the first tick to 5 ticks into round 2.
TEST_CASE("memory: no tick of a fight allocates") {
    const MapData map = arena();
    World world;
    loadDuel(world, map, memoryConfig());
    const Commands cmds = duelCmds();

    BrokenTicks allocating;
    int killTick = 0;
    bool hasDeath = false;
    int lastTick = mostTicks();
    for (int tick = 1; tick <= lastTick; ++tick) {
        const long before = allocationCount.load();
        world.tick(cmds);
        allocating.add(tick, allocationCount.load() != before);
        if (killTick == 0 && world.state().phase == MatchPhase::RoundEnd) {
            killTick = tick;
            hasDeath = !eventsOf(world, EventType::Death).empty();
            lastTick = tick + kRoundEndTicks + kTicksIntoRound2;
        }
    }
    REQUIRE(killTick > 0);
    REQUIRE(hasDeath);
    REQUIRE(world.state().phase == MatchPhase::Playing);
    REQUIRE(world.state().roundTimer == kTicksIntoRound2);
    REQUIRE(world.state().roundsWon == Score{1, 0});
    CAPTURE(allocating.firstTick);
    CHECK(allocating.count == 0);
}

// Criterion R8 (ADR 8 rule 7): the world keeps nothing about a weapon outside its state. Run 1
// plays the fight up to the kill and 2 intervals on. A second world, which has fired before,
// restores a copy of run 1 and must go on exactly as run 1 did.
TEST_CASE("memory: a restored fight goes on exactly as the run that it came from") {
    const int interval = baseRow().fireInterval;
    const int nextTicks = 2 * interval;
    const MapData map = arena();
    const MatchConfig config = memoryConfig();
    const Commands cmds = duelCmds();

    // Run 1. `run[t]` is what tick `t` left, and `run[0]` is the state before the first tick.
    World first;
    loadDuel(first, map, config);
    std::vector<TickRecord> run;
    run.push_back(recordOf(first));
    int killTick = 0;
    for (int tick = 1; tick <= mostTicks() && killTick == 0; ++tick) {
        first.tick(cmds);
        run.push_back(recordOf(first));
        if (first.state().phase == MatchPhase::RoundEnd) {
            killTick = tick;
        }
    }
    REQUIRE(killTick > 0);
    for (int tick = killTick + 1; tick <= killTick + nextTicks; ++tick) {
        first.tick(cmds);
        run.push_back(recordOf(first));
    }
    REQUIRE(run[1].state.players[static_cast<std::size_t>(kShooter)].refireTimer == interval);

    struct Row {
        std::string name;
        int tick; // the copy is the state after this tick of run 1
    };
    const std::vector<Row> rows = {
        {"after a shot tick", 1},
        {"in the middle of a refire interval", 1 + interval / 2},
        {"after the kill tick", killTick},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World second;
        loadDuel(second, map, config);
        for (int tick = 1; tick <= 3; ++tick) {
            second.tick(cmds);
        }
        second.restoreState(run[static_cast<std::size_t>(row.tick)].state);

        BrokenTicks differing;
        for (int tick = row.tick + 1; tick <= row.tick + nextTicks; ++tick) {
            const TickRecord &expected = run[static_cast<std::size_t>(tick)];
            second.tick(cmds);
            differing.add(tick, second.hash() != expected.hash ||
                                    !sameEvents(second.events(), expected.events));
        }
        CAPTURE(differing.firstTick);
        CHECK(differing.count == 0);
    }
}
