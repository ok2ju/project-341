#include "newcomers.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace newcomers;
using skills::kAllSkillButtons;
using skills::viewCmd;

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

constexpr int kTicks = 240;
constexpr int kUseTick = 5;       // the three teammates use every skill
constexpr int kReleaseTick = 100; // of the coil gun

// Slot 0 is Pike with the coil gun, slot 1 is Rook and slot 2 is Ember. The enemies have no
// character. Slot 6 walks into the trigger of Ember.
MatchConfig scriptConfig() {
    MatchConfig config = skills::skillConfig(coilGun().character);
    config.characters[kTeammate] = drift().character;
    config.characters[kSecondTeammate] = kicker().character;
    return config;
}

void startScript(World &world, const MapData &map) {
    shots::startPlaying(world, map, scriptConfig());
    skills::stage(world);
    for (const int slot : skills::kActiveSlots) {
        signature::setHealth(world, slot, signature::kToughHealth);
    }
    placeOnGround(world, kUser, {-600.0f, -500.0f, 24.0f});
    placeOnGround(world, kTeammate, {-600.0f, 200.0f, 24.0f});
    placeOnGround(world, kSecondTeammate, {-200.0f, 0.0f, 24.0f});
    placeOnGround(world, kSecondEnemy, {-200.0f, 420.0f, 24.0f});
    loadout::takeInHand(world, kSignatureSlot, kUser);
}

// The commands of tick `tick`, which starts at 1. Ember stands farther south after its Flicker, so
// it aims at the way of slot 6.
Commands scriptCommands(int tick) {
    const std::uint16_t skillButtons = tick == kUseTick ? kAllSkillButtons : std::uint16_t{0};
    const std::uint16_t fire = tick < kReleaseTick ? kButtonFire : std::uint16_t{0};
    Commands cmds{};
    cmds[kUser] = viewCmd(0.0f, -10.0f, static_cast<std::uint16_t>(skillButtons | fire));
    cmds[kTeammate] = viewCmd(-90.0f, 0.0f, skillButtons);
    cmds[kSecondTeammate] = viewCmd(90.0f, -11.0f, skillButtons);
    cmds[kSecondEnemy] = forwardCmd(-90.0f);
    return cmds;
}

// What the test is about, in the state after a tick.
struct Content {
    bool teleport = false;
    bool airFactor = false;
    bool strip = false;
    bool trigger = false;
    bool triggerFired = false;
    bool charge = false;
    bool chargeShot = false;

    void add(const World &world) {
        const WorldState &state = world.state();
        for (const GameEvent &event : shots::eventsOf(world, EventType::SkillUse)) {
            teleport = teleport || (event.param == blink().id() &&
                                    glm::distance(event.pos, event.pos2) > 100.0f);
        }
        airFactor = airFactor || state.players[kTeammate].airEffect.ticksLeft > 0;
        charge = charge || state.players[kUser].chargeTimer == coilGun().row().chargeTicks;
        chargeShot = chargeShot || eventCount(world, EventType::WeaponFire, kUser) == 1;
        bool hasTrigger = false;
        for (const Area &area : state.areas) {
            strip = strip || (area.ticksLeft > 0 && area.way != glm::vec3(0.0f));
            hasTrigger = hasTrigger || (area.ticksLeft > 0 && area.skill == kicker().id());
        }
        triggerFired = triggerFired || (trigger && !hasTrigger);
        trigger = trigger || hasTrigger;
    }
};

} // namespace

// Criterion R25 (ADR 8, rules 2, 3 and 7).
TEST_CASE("memory: a tick with every new part allocates nothing and a restored copy goes on with "
          "the same hash (7 copy points)") {
    const MapData map = skills::arena();
    const long counted = allocationCount.load();
    ::operator delete(::operator new(16));
    REQUIRE(allocationCount.load() == counted + 1); // the counter works
    REQUIRE(kicker().row().durationTicks > kTicks); // so only an enemy ends the trigger

    World first;
    startScript(first, map);
    std::vector<WorldState> states{first.state()};
    std::vector<std::uint64_t> hashes{first.hash()};
    BrokenTicks allocating;
    Content content;
    for (int tick = 1; tick <= kTicks; ++tick) {
        const Commands cmds = scriptCommands(tick);
        const long before = allocationCount.load();
        first.tick(cmds);
        const long after = allocationCount.load();
        allocating.add(tick, after != before);
        content.add(first);
        states.push_back(first.state());
        hashes.push_back(first.hash());
    }
    CAPTURE(allocating.firstTick);
    CHECK(allocating.count == 0);
    CHECK(content.teleport);
    CHECK(content.airFactor);
    CHECK(content.strip);
    CHECK(content.trigger);
    CHECK(content.triggerFired);
    CHECK(content.charge);
    CHECK(content.chargeShot);

    for (const int copyTick : {0, 1, kUseTick - 1, kUseTick, 30, kReleaseTick - 1, 130}) {
        CAPTURE(copyTick);
        World second; // in the middle of something else
        startScript(second, map);
        for (int n = 0; n < 3; ++n) {
            advance(second, kUser, shots::fireAlong(200.0f, 0.0f, kAllSkillButtons));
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
