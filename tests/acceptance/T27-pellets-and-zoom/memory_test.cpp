#include <doctest/doctest.h>

#include "signature.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <span>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace rounds;
using namespace shots;
using namespace weapons;
using namespace loadout;
using namespace signature;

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

const PlayerState &playerIn(const TickRecord &record, int slot) {
    return record.state.players[static_cast<std::size_t>(slot)];
}

// The script of Mast. `tick` counts from 1. The zoom button is held all the time. Slot 2 is in hand
// from the start.
struct Script {
    int zoomed = 1 + kZoomInTicks; // the zoom is active for the first time
    int shot = zoomed + 5;         // zoomed
    int wait;                      // the last tick of the refire wait of that shot
    int second;                    // zoomed
    int early;                     // a shot in the middle of a zoom-in
    int reload;
    int away; // a switch to slot 1, zoomed
    int back;
    int end;

    explicit Script(const WeaponRow &rifle)
        : wait(shot + rifle.fireInterval - 1), second(wait + 1 + kZoomInTicks + 5),
          early(second + rifle.fireInterval + (kZoomInTicks / 2)), reload(early + 5),
          away(reload + rifle.reloadTicks + kZoomInTicks + 5), back(away + kSwitchTicks + 5),
          end(back + kSwitchTicks + kZoomInTicks + 5) {}

    UserCmd command(int tick) const {
        std::uint16_t buttons = 0;
        if (tick == shot || tick == second || tick == early) {
            buttons = kButtonFire;
        } else if (tick == reload) {
            buttons = kButtonReload;
        }
        UserCmd cmd = zoomCmd(buttons);
        if (tick == away) {
            cmd.weapon = kBaseSlot;
        } else if (tick == back) {
            cmd.weapon = kSignatureSlot;
        }
        return cmd;
    }
};

} // namespace

// Criterion R17 (ADR 8, rules 2, 3 and 7), and the worry "a state restored in the middle of a
// zoom-in goes on differently". Slot 0 is Mast with the script above. Slot 5 is Bolt: it holds fire
// and zoom with the scatter gun and hits Mast, who has much health.
TEST_CASE(
    "memory: pellets and zooms and zoomed shots allocate nothing and keep nothing outside the "
    "state (two runs and 6 copy points)") {
    REQUIRE(kZoomInTicks > 3);
    const MapData map = arena();
    const MatchConfig config = configOf(mast(), bolt());
    const Script script(longRifle());
    const auto commands = [&script](int tick) {
        Commands cmds{};
        cmds[static_cast<std::size_t>(kShooter)] = script.command(tick);
        cmds[static_cast<std::size_t>(kTarget)] = fireAlong(180.0f, 0.0f, kButtonZoom);
        return cmds;
    };
    const auto startWorld = [&map, &config](World &world) {
        startPlaying(world, map, config);
        for (const int slot : {kShooter, kTarget}) {
            readySignature(world, kNoZoom, slot);
            setHealth(world, slot, kToughHealth);
        }
    };

    // The counter works: a direct call of operator new raises it.
    const long counted = allocationCount.load();
    ::operator delete(::operator new(16));
    REQUIRE(allocationCount.load() == counted + 1);

    // Run 1. `run[t]` is what tick `t` left, and `run[0]` is the start.
    World first;
    startWorld(first);
    std::vector<TickRecord> run;
    run.push_back(recordOf(first));
    BrokenTicks allocating;
    for (int tick = 1; tick <= script.end; ++tick) {
        const Commands cmds = commands(tick);
        // Nothing stands between the two reads but the tick.
        const long before = allocationCount.load();
        first.tick(cmds);
        const long after = allocationCount.load();
        allocating.add(tick, after != before);
        run.push_back(recordOf(first));
    }
    REQUIRE(first.state().phase == MatchPhase::Playing);
    CAPTURE(allocating.firstTick);
    CHECK(allocating.count == 0);

    // The run holds what the test is about.
    int zoomStarts = 0;
    int zoomedShots = 0;
    int otherShots = 0;
    int switches = 0;
    int pelletHits = 0;
    int reloads = 0;
    for (std::size_t tick = 1; tick < run.size(); ++tick) {
        const PlayerState &before = playerIn(run[tick - 1], kShooter);
        const PlayerState &after = playerIn(run[tick], kShooter);
        zoomStarts += after.zoomed && !before.zoomed ? 1 : 0;
        reloads += after.magazine[1] > before.magazine[1] ? 1 : 0;
        for (const GameEvent &event : run[tick].events) {
            const bool isMast = event.player == kShooter;
            const bool isShot = isMast && event.type == EventType::WeaponFire;
            zoomedShots += isShot && before.zoomed ? 1 : 0;
            otherShots += isShot && !before.zoomed ? 1 : 0;
            switches += isMast && event.type == EventType::WeaponSwitch ? 1 : 0;
            pelletHits += isMast && event.type == EventType::Damage ? 1 : 0;
        }
    }
    CHECK(zoomStarts == 4);
    CHECK(zoomedShots == 2);
    CHECK(otherShots == 1);
    CHECK(switches == 2);
    CHECK(reloads == 1);
    CHECK(pelletHits > 0);

    // Goes on from the state after tick `from` of run 1.
    const auto countDiffering = [&run, &commands, &script](World &world, int from) {
        BrokenTicks differing;
        for (int tick = from + 1; tick <= script.end; ++tick) {
            world.tick(commands(tick));
            const TickRecord &record = run[static_cast<std::size_t>(tick)];
            differing.add(tick, world.hash() != record.hash ||
                                    !sameEvents(world.events(), record.events));
        }
        return differing;
    };

    World again;
    startWorld(again);
    const BrokenTicks secondRun = countDiffering(again, 0);
    CAPTURE(secondRun.firstTick);
    CHECK(secondRun.count == 0);

    struct Row {
        std::string name;
        int tick; // the copy is the state after this tick of run 1
    };
    const std::vector<Row> rows = {
        {"in the middle of a zoom-in", kZoomInTicks / 2},
        {"one tick before the zoom", script.zoomed - 1},
        {"in zoom", script.zoomed + 1},
        {"in the tick of a zoomed shot", script.shot},
        {"in the last tick of the refire wait", script.wait},
        {"in the middle of the reload", script.reload + (longRifle().reloadTicks / 2)},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        // Another world, in the middle of another zoom-in.
        World second;
        startWorld(second);
        for (int tick = 1; tick <= 3; ++tick) {
            advance(second, kShooter, zoomCmd());
        }
        second.restoreState(run[static_cast<std::size_t>(row.tick)].state);
        const BrokenTicks differing = countDiffering(second, row.tick);
        CAPTURE(differing.firstTick);
        CHECK(differing.count == 0);
    }
}
