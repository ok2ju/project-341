#include "roster.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace roster;
using namespace skills;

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

constexpr int kTicks = 200;
constexpr int kUseTick = 5; // Kite and Moss use every skill

// Slot 0 is Kite, slot 1 is Moss with the lance, and slot 2 is Flint with the lobber. The enemies
// have no character. Slot 5 stands in front of the lance, and slot 6 walks into the trigger.
MatchConfig scriptConfig() {
    MatchConfig config = skillConfig(tether().character);
    config.characters[kTeammate] = lance().character;
    config.characters[kSecondTeammate] = lobber().character;
    return config;
}

void startScript(World &world, const MapData &map) {
    shots::startPlaying(world, map, scriptConfig());
    stage(world);
    for (const int slot : kActiveSlots) {
        signature::setHealth(world, slot, kToughHealth);
    }
    placeOnGround(world, kUser, {-600.0f, -400.0f, 24.0f});
    placeOnGround(world, kTeammate, {-200.0f, 0.0f, 24.0f});
    placeOnGround(world, kSecondTeammate, {-600.0f, 200.0f, 24.0f});
    placeOnGround(world, kEnemy, {0.0f, 0.0f, 24.0f});
    placeOnGround(world, kSecondEnemy, {-200.0f, 420.0f, 24.0f});
    loadout::takeInHand(world, kSignatureSlot, kTeammate);
    loadout::takeInHand(world, kSignatureSlot, kSecondTeammate);
}

// The commands of tick `tick`, which starts at 1.
Commands scriptCommands(int tick) {
    const std::uint16_t skillButtons = tick == kUseTick ? kAllSkillButtons : std::uint16_t{0};
    Commands cmds{};
    cmds[kUser] = viewCmd(0.0f, 0.0f, skillButtons);
    cmds[kTeammate] = viewCmd(tick == kUseTick ? 90.0f : 0.0f, tick == kUseTick ? -11.0f : 0.0f,
                              static_cast<std::uint16_t>(skillButtons | kButtonFire));
    cmds[kSecondTeammate] = shots::fireAlong(-15.0f, 15.0f);
    cmds[kSecondEnemy] = forwardCmd(-90.0f);
    return cmds;
}

// What the test is about, in the state after a tick.
struct Content {
    bool tether = false;
    bool reduction = false;
    bool cloud = false;
    bool trigger = false;
    bool slow = false;
    bool projectile = false;
    bool beam = false;

    void add(const World &world) {
        const WorldState &state = world.state();
        tether = tether || state.players[kUser].tetherEffect.ticksLeft > 0;
        reduction = reduction || state.players[kUser].reductionEffect.ticksLeft > 0;
        slow = slow || state.players[kSecondEnemy].slowEffect.ticksLeft > 0;
        beam = beam || state.players[kTeammate].beamShots > 1;
        projectile = projectile || activeProjectiles(world) > 0;
        for (const Area &area : state.areas) {
            cloud = cloud || (area.ticksLeft > 0 && area.skill == smoke().id());
            trigger = trigger || (area.ticksLeft > 0 && area.skill == snare().id());
        }
    }
};

} // namespace

// Criterion R23 (ADR 8, rules 2, 3 and 7).
TEST_CASE("memory: a tick with every new part allocates nothing and a restored copy goes on with "
          "the same hash (6 copy points)") {
    const MapData map = arena();
    const long counted = allocationCount.load();
    ::operator delete(::operator new(16));
    REQUIRE(allocationCount.load() == counted + 1); // the counter works

    World first;
    startScript(first, map);
    std::vector<WorldState> states{first.state()};
    std::vector<std::uint64_t> hashes{first.hash()};
    BrokenTicks allocating;
    Content content;
    int fires = 0;
    for (int tick = 1; tick <= kTicks; ++tick) {
        const Commands cmds = scriptCommands(tick);
        const long before = allocationCount.load();
        first.tick(cmds);
        const long after = allocationCount.load();
        allocating.add(tick, after != before);
        content.add(first);
        fires += eventCount(first, EventType::WeaponFire, kTeammate);
        states.push_back(first.state());
        hashes.push_back(first.hash());
    }
    CAPTURE(allocating.firstTick);
    CHECK(allocating.count == 0);
    CHECK(content.tether);
    CHECK(content.reduction);
    CHECK(content.cloud);
    CHECK(content.trigger);
    CHECK(content.slow);
    CHECK(content.projectile);
    CHECK(content.beam);
    CHECK(fires > 1);

    for (const int copyTick : {0, 1, kUseTick, 18, 60, 120}) {
        CAPTURE(copyTick);
        World second; // in the middle of something else
        startScript(second, map);
        for (int n = 0; n < 3; ++n) {
            advance(second, kTeammate, shots::fireAlong(200.0f, 0.0f, kAllSkillButtons));
        }
        second.restoreState(states[static_cast<std::size_t>(copyTick)]);
        BrokenTicks differing;
        for (int tick = copyTick + 1; tick <= kTicks; ++tick) {
            second.tick(scriptCommands(tick));
            differing.add(tick, second.hash() != hashes[static_cast<std::size_t>(tick)]);
        }
        CAPTURE(differing.firstTick);
        CHECK(differing.count == 0);
    }
}
