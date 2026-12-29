#include <doctest/doctest.h>

#include "loadout.h"

#include <algorithm>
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

// The script of one player. `tick` counts from 1. Fire is held, but not in the ticks of a reload
// key.
struct Script {
    int toSignature = 40;
    int away = toSignature + kSwitchTicks + 10; // back to slot 1
    int again = away + (kSwitchTicks / 2);      // and to slot 2 in the middle of that switch
    int reload;                                 // the key for the signature weapon
    int toBase;
    int baseReload;
    int end;

    explicit Script(const WeaponRow &signature)
        : reload(again + kSwitchTicks + signature.fireInterval + 10),
          toBase(reload + signature.reloadTicks + 10), baseReload(toBase + kSwitchTicks + 40),
          end(baseReload + baseRow().reloadTicks + 40) {}

    UserCmd command(int tick, float yaw) const {
        UserCmd cmd = tick == reload || tick == baseReload ? reloadCmd() : fireAlong(yaw);
        cmd.yaw = yaw;
        if (tick == toSignature || tick == again) {
            cmd.weapon = kSignatureSlot;
        } else if (tick == away || tick == toBase) {
            cmd.weapon = kBaseSlot;
        }
        return cmd;
    }
};

constexpr int kDelay = 17; // slot 5 runs its script this many ticks later

const PlayerState &playerIn(const TickRecord &record, int slot) {
    return record.state.players[static_cast<std::size_t>(slot)];
}

} // namespace

// Criterion R15 (ADR 8, rules 2, 3 and 7), and the worry "a state restored in the middle of a
// switch goes on differently". Slot 0 is Mast and slot 5 is Bolt. Each fires at the wall behind it,
// so nobody is hit and the round goes on.
TEST_CASE(
    "memory: switches and shots and reloads of both weapons allocate nothing and keep nothing "
    "outside the state (two runs and 5 copy points)") {
    REQUIRE(kSwitchTicks > 3);
    const MapData map = arena();
    const MatchConfig config = configOf(mast(), bolt());
    const Script mastScript(rowOf(mast(), kSignatureSlot));
    const Script boltScript(rowOf(bolt(), kSignatureSlot));
    const int lastTick = std::max(mastScript.end, boltScript.end + kDelay);
    const auto commands = [&mastScript, &boltScript](int tick) {
        Commands cmds{};
        cmds[static_cast<std::size_t>(kShooter)] = mastScript.command(tick, 180.0f);
        cmds[static_cast<std::size_t>(kTarget)] = boltScript.command(tick - kDelay, 0.0f);
        return cmds;
    };

    // The counter works: a direct call of operator new raises it.
    const long counted = allocationCount.load();
    ::operator delete(::operator new(16));
    REQUIRE(allocationCount.load() == counted + 1);

    // Run 1. `run[t]` is what tick `t` left, and `run[0]` is the start.
    World first;
    startPlaying(first, map, config);
    std::vector<TickRecord> run;
    run.push_back(recordOf(first));
    BrokenTicks allocating;
    for (int tick = 1; tick <= lastTick; ++tick) {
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

    // The run holds what the test is about: for each player three or more switches, a shot of each
    // weapon and a finished reload of each weapon.
    for (const int slot : {kShooter, kTarget}) {
        CAPTURE(slot);
        const std::uint8_t signature = weaponOf(config.characters[slot], kSignatureSlot);
        int switches = 0;
        int baseShots = 0;
        int signatureShots = 0;
        int baseReloads = 0;
        int signatureReloads = 0;
        for (std::size_t tick = 1; tick < run.size(); ++tick) {
            for (const GameEvent &event : run[tick].events) {
                if (event.player != slot) {
                    continue;
                }
                switches += event.type == EventType::WeaponSwitch ? 1 : 0;
                const bool isShot = event.type == EventType::WeaponFire;
                baseShots += isShot && event.param == kBaseWeapon ? 1 : 0;
                signatureShots += isShot && event.param == signature ? 1 : 0;
            }
            const PlayerState &before = playerIn(run[tick - 1], slot);
            const PlayerState &after = playerIn(run[tick], slot);
            baseReloads += after.magazine[0] > before.magazine[0] ? 1 : 0;
            signatureReloads += after.magazine[1] > before.magazine[1] ? 1 : 0;
        }
        REQUIRE(switches == 4);
        REQUIRE(baseShots > 0);
        REQUIRE(signatureShots > 0);
        REQUIRE(baseReloads == 1);
        REQUIRE(signatureReloads == 1);
    }

    // Goes on from the state after tick `from` of run 1.
    const auto countDiffering = [&run, &commands, lastTick](World &world, int from) {
        BrokenTicks differing;
        for (int tick = from + 1; tick <= lastTick; ++tick) {
            world.tick(commands(tick));
            const TickRecord &record = run[static_cast<std::size_t>(tick)];
            differing.add(tick, world.hash() != record.hash ||
                                    !sameEvents(world.events(), record.events));
        }
        return differing;
    };

    World again;
    startPlaying(again, map, config);
    const BrokenTicks secondRun = countDiffering(again, 0);
    CAPTURE(secondRun.firstTick);
    CHECK(secondRun.count == 0);

    struct Row {
        std::string name;
        int tick; // the copy is the state after this tick of run 1
    };
    const std::vector<Row> rows = {
        {"in the tick that starts a switch", mastScript.toSignature},
        {"in the middle of a switch", mastScript.toSignature + (kSwitchTicks / 2)},
        {"one tick before the end of a switch", mastScript.toSignature + kSwitchTicks - 1},
        {"in the middle of the way back", mastScript.again + (kSwitchTicks / 2)},
        {"in the middle of a reload of the rifle",
         mastScript.reload + (rowOf(mast(), kSignatureSlot).reloadTicks / 2)},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        // Another world, in the middle of another switch.
        World second;
        startPlaying(second, map, config);
        advance(second, kShooter, asking(kSignatureSlot));
        idle(second, 5);
        second.restoreState(run[static_cast<std::size_t>(row.tick)].state);
        const BrokenTicks differing = countDiffering(second, row.tick);
        CAPTURE(differing.firstTick);
        CHECK(differing.count == 0);
    }
}
