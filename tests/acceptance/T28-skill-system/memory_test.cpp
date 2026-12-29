#include "skills.h"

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

// One tick of run 1: its commands, and what it left.
struct TickRecord {
    Commands cmds{};
    WorldState state;
    std::uint64_t hash = 0;
    std::vector<GameEvent> events;
};

TickRecord recordOf(const World &world, const Commands &cmds) {
    return {cmds, world.state(), world.hash(), {world.events().begin(), world.events().end()}};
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

// The team A of the script: Bolt and two of Mast. Slots 0 and 1 use their three skills in the first
// tick of each round. The enemies have no character. Slot 6 shoots the team, one player after the
// other, and slot 7 runs through the area of slot 0.
constexpr std::array<int, 3> kVictims{kUser, kTeammate, kSecondTeammate};
constexpr float kDownPitch = -20.0f; // slot 0 looks at the floor in front of slot 7

MatchConfig scriptConfig() {
    MatchConfig config = skillConfig(mast());
    config.characters[kUser] = bolt();
    config.freezeTicks = rounds::kFreeze;
    config.roundEndTicks = rounds::kRoundEnd;
    return config;
}

// The start of the script, in Playing: slot 1 looks at the enemy 5 and at the wounded teammate 2.
void startScript(World &world, const MapData &map) {
    shots::startPlaying(world, map, scriptConfig());
    placeOnGround(world, kTeammate, kUserSpot);
    placeOnGround(world, kEnemy, kEnemySpot);
    placeOnGround(world, kSecondTeammate, kTeammateSpot);
    placeOnGround(world, kUser, {-128.0f, 250.0f, 24.0f});
    placeOnGround(world, kThirdEnemy, {-60.0f, 310.0f, 24.0f});
    placeOnGround(world, kSecondEnemy, {-128.0f, 600.0f, 24.0f});
    shots::editPlayer(world, kSecondTeammate, [](PlayerState &player) { player.health = 50; });
}

// The commands of the next tick, from the state before it.
Commands scriptCommands(const World &world, bool isFirstTick) {
    const bool usesSkills = isFirstTick || world.state().phase == MatchPhase::Freeze;
    const std::uint16_t skillButtons = usesSkills ? kAllSkillButtons : std::uint16_t{0};
    const std::uint16_t jump = isFirstTick ? std::uint16_t{0} : kButtonJump;
    Commands cmds{};
    cmds[kUser] = viewCmd(0.0f, kDownPitch, skillButtons);
    cmds[kTeammate] = viewCmd(0.0f, 0.0f, static_cast<std::uint16_t>(skillButtons | jump));
    cmds[kThirdEnemy] = forwardCmd();
    for (const int victim : kVictims) {
        if (playerOf(world, victim).alive) {
            cmds[kSecondEnemy] = shots::shotCmd(world, kSecondEnemy,
                                                shots::targetPoint(world, victim, HitZone::Body));
            break;
        }
    }
    return cmds;
}

} // namespace

// Criterion A7 (ADR 8, rules 2, 3 and 7), and the worries "a restored state goes on differently",
// "the script never uses one of the six skills" and "tick allocates memory".
TEST_CASE("memory: a script with all six skills allocates nothing and keeps nothing outside the "
          "state (two runs and 6 copy points)") {
    const MapData map = arena();

    // The counter works: a direct call of operator new raises it.
    const long counted = allocationCount.load();
    ::operator delete(::operator new(16));
    REQUIRE(allocationCount.load() == counted + 1);

    // Run 1. `run[t]` is tick `t`, and `run[0]` is the start. It ends 60 ticks into round 2.
    World first;
    startScript(first, map);
    std::vector<TickRecord> run;
    run.push_back(recordOf(first, {}));
    BrokenTicks allocating;
    std::size_t firstDeath = 0;
    std::size_t roundEnd = 0;
    std::size_t roundTwo = 0;
    while (roundTwo == 0 || run.size() <= roundTwo + 60) {
        REQUIRE(run.size() < 3000);
        const std::size_t tick = run.size();
        const Commands cmds = scriptCommands(first, tick == 1);
        // Nothing stands between the two reads but the tick.
        const long before = allocationCount.load();
        first.tick(cmds);
        const long after = allocationCount.load();
        allocating.add(static_cast<int>(tick), after != before);
        run.push_back(recordOf(first, cmds));
        if (firstDeath == 0 && !shots::eventsOf(first, EventType::Death).empty()) {
            firstDeath = tick;
        }
        if (roundEnd == 0 && first.state().phase == MatchPhase::RoundEnd) {
            roundEnd = tick;
        }
        if (roundTwo == 0 && roundEnd > 0 && first.state().phase == MatchPhase::Playing) {
            roundTwo = tick;
        }
    }
    CAPTURE(allocating.firstTick);
    CHECK(allocating.count == 0);

    // The run holds what the test is about.
    std::vector<int> used;
    int deaths = 0;
    int slowTicks = 0;
    for (const TickRecord &record : run) {
        for (const GameEvent &event : record.events) {
            deaths += event.type == EventType::Death ? 1 : 0;
            if (event.type == EventType::SkillUse) {
                used.push_back(event.param);
            }
        }
        const Area &area = record.state.areas[0];
        slowTicks += area.ticksLeft > 0 &&
                             glm::distance(area.origin, record.state.players[kThirdEnemy].origin) <
                                 slowField().row().radius
                         ? 1
                         : 0;
    }
    for (const Skill &skill : allSkills()) {
        CAPTURE(skill.name);
        CHECK(std::ranges::count(used, int{skill.id()}) >= 1);
    }
    CHECK(deaths == 3);
    CHECK(slowTicks > 0);
    constexpr std::size_t kMiddle = 20;
    REQUIRE(firstDeath > kMiddle);
    const WorldState &middle = run[kMiddle].state;
    REQUIRE(middle.players[kUser].shieldEffect.ticksLeft > 0);
    REQUIRE(middle.players[kTeammate].gravityEffect.ticksLeft > 0);
    REQUIRE(middle.players[kSecondTeammate].healEffect.ticksLeft > 0);
    REQUIRE(middle.areas[0].ticksLeft > 0);

    // Goes on from the state after tick `from` of run 1.
    const auto countDiffering = [&run](World &world, std::size_t from) {
        BrokenTicks differing;
        for (std::size_t tick = from + 1; tick < run.size(); ++tick) {
            world.tick(run[tick].cmds);
            differing.add(static_cast<int>(tick),
                          world.hash() != run[tick].hash ||
                              !sameEvents(world.events(), run[tick].events));
        }
        return differing;
    };

    World again;
    startScript(again, map);
    const BrokenTicks secondRun = countDiffering(again, 0);
    CAPTURE(secondRun.firstTick);
    CHECK(secondRun.count == 0);

    struct Row {
        std::string name;
        std::size_t tick; // the copy is the state after this tick of run 1
    };
    const std::vector<Row> rows = {
        {"in the tick of the uses", 1},
        {"in the middle of every effect", kMiddle},
        {"one tick before the first death", firstDeath - 1},
        {"in the tick of the first death", firstDeath},
        {"in RoundEnd", roundEnd + 1},
        {"in the tick of the uses of round 2", roundTwo},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        // Another world, in the middle of other uses.
        World second;
        startScript(second, map);
        for (int tick = 1; tick <= 5; ++tick) {
            advance(second, kUser, viewCmd(kAwayYaw, 0.0f, kAllSkillButtons));
        }
        second.restoreState(run[row.tick].state);
        const BrokenTicks differing = countDiffering(second, row.tick);
        CAPTURE(differing.firstTick);
        CHECK(differing.count == 0);
    }
}
