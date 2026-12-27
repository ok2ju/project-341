#include <doctest/doctest.h>

#include "rounds.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <span>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace rounds;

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

// Test inputs for `roundLimitTicks` and for the ticks that follow a copy point.
const int kLimit = 4;
const int kNextTicks = 10;

// The commands of tick `tick`: fixed, and different for each tick and each slot.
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

// Criterion R3 (ADR 8 rule 3): the phase changes, the round start and MatchEnd allocate nothing.
TEST_CASE("memory: no tick of a whole match allocates") {
    const int ticksAfterMatchEnd = 10;
    const int mostTicks = 100;
    const MapData map = spawnCountMap(2, 2);
    MatchConfig config = neutralMatchConfig();
    config.teamSize = 2;
    config.roundsToWin = 2;
    config.freezeTicks = 2;
    config.roundEndTicks = 2;
    World world;
    loadWorld(world, map, config);
    Commands cmds;
    cmds.fill(forwardCmd(0.0f, kButtonJump));

    BrokenTicks allocating;
    int matchEndTicks = 0;
    for (int tick = 1; tick <= mostTicks && matchEndTicks <= ticksAfterMatchEnd; ++tick) {
        // Team A wins each round on the tick after its first Playing tick.
        if (world.state().phase == MatchPhase::Playing) {
            killTeam(world, kTeamB);
        }
        const long before = allocationCount.load();
        world.tick(cmds);
        allocating.add(tick, allocationCount.load() != before);
        matchEndTicks += world.state().phase == MatchPhase::MatchEnd ? 1 : 0;
    }
    REQUIRE(world.state().phase == MatchPhase::MatchEnd);
    CHECK(world.state().roundsWon == Score{2, 0});
    CAPTURE(allocating.firstTick);
    CHECK(allocating.count == 0);
}

// Criterion R4 (ADR 8 rule 7): the world keeps nothing about the round outside its state. Run 1
// plays two rounds that end at the round limit. A second world, which has run other ticks before,
// restores a copy of run 1 and must go on exactly as run 1 did.
TEST_CASE("memory: a restored state goes on exactly as the run that it came from") {
    const int resultTick = kFreeze + kLimit;
    const int lastRoundEndTick = resultTick + kRoundEnd;
    struct Row {
        const char *name;
        int tick; // the copy is the state after this tick of run 1
    };
    const std::vector<Row> rows = {
        {"after load", 0},
        {"inside Freeze", 1},
        {"after the last Freeze tick", kFreeze},
        {"after the result tick", resultTick},
        {"after the last RoundEnd tick", lastRoundEndTick},
    };
    const MapData map = spawnCountMap(2, 2);
    MatchConfig config = neutralMatchConfig();
    config.teamSize = 2;
    config.freezeTicks = kFreeze;
    config.roundLimitTicks = kLimit;
    config.roundEndTicks = kRoundEnd;

    // Run 1. `run[t]` is what tick `t` left, and `run[0]` is the state after `load`.
    World first;
    loadWorld(first, map, config);
    std::vector<TickRecord> run;
    run.push_back({first.state(), first.hash(), {}});
    for (int tick = 1; tick <= 2 * lastRoundEndTick; ++tick) {
        first.tick(scriptCmds(tick));
        run.push_back(
            {first.state(), first.hash(), {first.events().begin(), first.events().end()}});
    }
    const auto phaseAfter = [&run](int tick) {
        return run[static_cast<std::size_t>(tick)].state.phase;
    };
    REQUIRE(phaseAfter(kFreeze) == MatchPhase::Freeze);
    REQUIRE(phaseAfter(kFreeze + 1) == MatchPhase::Playing);
    REQUIRE(phaseAfter(resultTick - 1) == MatchPhase::Playing);
    REQUIRE(phaseAfter(resultTick) == MatchPhase::RoundEnd);
    REQUIRE(phaseAfter(lastRoundEndTick) == MatchPhase::RoundEnd);
    REQUIRE(phaseAfter(lastRoundEndTick + 1) == MatchPhase::Freeze);
    REQUIRE(phaseAfter(lastRoundEndTick + resultTick) == MatchPhase::RoundEnd);

    for (const Row &row : rows) {
        CAPTURE(row.name);
        World second;
        loadWorld(second, map, config);
        for (int tick = 0; tick <= resultTick; ++tick) {
            advanceAll(second, forwardCmd(90.0f));
        }
        second.restoreState(run[static_cast<std::size_t>(row.tick)].state);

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
