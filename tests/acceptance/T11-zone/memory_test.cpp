#include <doctest/doctest.h>

#include "zone.h"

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
using namespace zone;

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

// Test inputs: `E`, and the ticks that follow a copy point.
const int kRoundEndTicks = 2;
const int kNextTicks = 10;

// With freezeTicks 0 the tick number of round 1 is its `roundTimer`.
const int kResultTick = kUnlock + kShortWin;
const int kFirstTickOfRound2 = kResultTick + kRoundEndTicks + 1;

// `W` 4 and `E` 2: team A wins round 1 by the zone on kResultTick.
MatchConfig memoryConfig() {
    MatchConfig config = zoneConfig(kShortWin);
    config.roundEndTicks = kRoundEndTicks;
    return config;
}

// The commands of tick `tick`: fixed, and different for each tick and each slot. Slot 0 moves less
// than 3 units per tick, so it stays in the zone up to the result tick.
Commands scriptCmds(int tick) {
    Commands cmds{};
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        const std::uint16_t buttons = (tick + slot) % 5 == 0 ? kButtonJump : std::uint16_t{0};
        UserCmd cmd = forwardCmd(static_cast<float>(tick * 7 + slot * 40), buttons);
        cmd.pitch = static_cast<float>(tick % 3);
        cmds[static_cast<std::size_t>(slot)] = cmd;
    }
    return cmds;
}

// What run 1 left after one tick.
struct TickRecord {
    WorldState state;
    std::uint64_t hash = 0;
    std::vector<GameEvent> events;
};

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

// Criterion R6 (ADR 8 rule 3): the unlock, the gain, the zone win and the next round start
// allocate nothing. Slot 0 is in the zone from the first tick.
TEST_CASE("memory: no tick of a round that the zone decides allocates") {
    const int ticksIntoRound2 = 5;
    const MapData map = zoneMap(1);
    World world;
    loadWorld(world, map, memoryConfig());
    putIn(world, kMover);

    BrokenTicks allocating;
    bool hasUnlockEvent = false;
    for (int tick = 1; tick < kFirstTickOfRound2 + ticksIntoRound2; ++tick) {
        const Commands cmds = scriptCmds(tick);
        const long before = allocationCount.load();
        world.tick(cmds);
        allocating.add(tick, allocationCount.load() != before);
        hasUnlockEvent = hasUnlockEvent || !unlockEvents(world).empty();
        if (tick == kResultTick) {
            REQUIRE(world.state().phase == MatchPhase::RoundEnd);
            REQUIRE(world.state().zoneCounter == Score{kShortWin, 0});
        }
    }
    REQUIRE(hasUnlockEvent);
    REQUIRE(world.state().phase == MatchPhase::Playing);
    REQUIRE(world.state().roundsWon == Score{1, 0});
    CAPTURE(allocating.firstTick);
    CHECK(allocating.count == 0);
}

// Criterion R6 (ADR 8 rule 7): the world keeps nothing about the zone outside its state. Run 1
// plays a round that team A wins by the zone, and goes on into round 2. A second world, which has
// unlocked and gained for team B before, restores a copy of run 1 and must go on exactly as run 1
// did.
TEST_CASE("memory: a restored zone state goes on exactly as the run that it came from") {
    struct Row {
        std::string name;
        int tick; // the copy is the state after this tick of run 1
    };
    const std::vector<Row> rows = {
        {"before the unlock tick", kUnlock - 1},
        {"after the unlock tick", kUnlock},
        {"after a gain tick", kUnlock + 1},
        {"after the result tick", kResultTick},
    };
    const MapData map = zoneMap(1);
    const MatchConfig config = memoryConfig();

    // Run 1. `run[t]` is what tick `t` left, and `run[0]` is the state before the first tick.
    World first;
    loadWorld(first, map, config);
    putIn(first, kMover);
    std::vector<TickRecord> run;
    run.push_back({first.state(), first.hash(), {}});
    for (int tick = 1; tick <= kResultTick + kNextTicks; ++tick) {
        first.tick(scriptCmds(tick));
        run.push_back(
            {first.state(), first.hash(), {first.events().begin(), first.events().end()}});
    }
    const auto stateAfter = [&run](int tick) -> const WorldState & {
        return run[static_cast<std::size_t>(tick)].state;
    };
    REQUIRE_FALSE(stateAfter(kUnlock - 1).zoneUnlocked);
    REQUIRE(stateAfter(kUnlock).zoneUnlocked);
    REQUIRE(stateAfter(kUnlock + 1).zoneCounter == Score{1, 0});
    REQUIRE(stateAfter(kResultTick - 1).phase == MatchPhase::Playing);
    REQUIRE(stateAfter(kResultTick).phase == MatchPhase::RoundEnd);
    REQUIRE(stateAfter(kResultTick).lastResult == RoundResult::TeamA);
    REQUIRE(stateAfter(kFirstTickOfRound2).phase == MatchPhase::Playing);
    REQUIRE(stateAfter(kFirstTickOfRound2).roundTimer == 1);

    for (const Row &row : rows) {
        CAPTURE(row.name);
        World second;
        loadWorld(second, map, config);
        putIn(second, kEnemy);
        idle(second, kUnlock + 2);
        second.restoreState(stateAfter(row.tick));

        BrokenTicks differing;
        for (int tick = row.tick + 1; tick <= row.tick + kNextTicks; ++tick) {
            const TickRecord &expected = run[static_cast<std::size_t>(tick)];
            second.tick(scriptCmds(tick));
            differing.add(tick, second.hash() != expected.hash ||
                                    !sameEvents(second.events(), expected.events));
        }
        CAPTURE(differing.firstTick);
        CHECK(differing.count == 0);
    }
}
