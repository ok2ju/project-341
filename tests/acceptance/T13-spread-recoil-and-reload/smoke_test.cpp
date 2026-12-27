#include <doctest/doctest.h>

#include "weapons.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace rounds;
using namespace shots;
using namespace weapons;

namespace {

constexpr std::uint64_t kWorldSeed = 1;
constexpr std::uint64_t kScriptSeed = 1;
constexpr std::uint32_t kMaxHoldTicks = 125;

// The script of plan.md: every slot holds fire on every tick and never the reload key. Its
// movement and its view come from a seeded generator of the test: each slot holds one random
// command for 1 to 125 ticks, then draws the next one.
class Script {
  public:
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
    std::uint32_t raw() { return pcg32Next(rng); }

    // 0 <= unit < 1
    float unit() { return static_cast<float>(raw() >> 8U) * (1.0f / 16777216.0f); }

    // -1, 0 or 1
    float axis() { return static_cast<float>(raw() % 3U) - 1.0f; }

    std::uint16_t button(std::uint16_t bit) { return raw() % 2U == 1U ? bit : std::uint16_t{0}; }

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
        cmd.buttons = static_cast<std::uint16_t>(kButtonFire | jump | crouch | walk);
        return cmd;
    }

    Pcg32 rng = pcg32Seed(kScriptSeed, 1);
    Commands held{};
    std::array<std::uint32_t, kMaxPlayers> ticksLeft{};
};

struct SmokeRun {
    int activeSlots = 0;
    std::string firstTickPhases;    // the MatchPhase events of tick 1
    std::string firstPlayingPhases; // and of tick freezeTicks + 1
    int freezeShots = 0;            // WeaponFire events of the freeze
    int firstPlayingShooters = 0;   // slots with one WeaponFire on tick freezeTicks + 1
    int firstPlayingMagazines = 0;  // slots with a magazine of M - 1 after that tick
    int lastTick = 0;
    std::string lastTickPhases;
    MatchPhase lastPhase = MatchPhase::Freeze;
    RoundResult lastResult = RoundResult::None;
    BrokenTicks invalid;
    BrokenTicks wrongMagazine;    // under 0 or above M
    BrokenTicks wrongReloadTimer; // under 0 or above R
    BrokenTicks wrongRecoil;      // a part above recoilMax in size
    std::uint64_t hashAtLoad = 0;
    std::vector<std::uint64_t> hashes; // after every 1,000th tick and after the last tick
};

// One round on arena01 with the default config and seed 1, up to its first RoundEnd tick. The
// round limit ends the round on tick freezeTicks + roundLimitTicks at the latest.
SmokeRun smokeRun(const MapData &map) {
    const MatchConfig config;
    const WeaponRow weapon = baseRow();
    World world;
    loadWorld(world, map, config, kWorldSeed);
    Script script;

    SmokeRun run;
    run.hashAtLoad = world.hash();
    const int firstPlayingTick = config.freezeTicks + 1;
    const int mostTicks = config.freezeTicks + config.roundLimitTicks;
    for (int tick = 1; tick <= mostTicks && world.state().phase != MatchPhase::RoundEnd; ++tick) {
        world.tick(script.next());
        run.lastTick = tick;

        if (tick == 1) {
            run.firstTickPhases = phaseEvents(world);
        }
        if (tick <= config.freezeTicks) {
            run.freezeShots += static_cast<int>(eventsOf(world, EventType::WeaponFire).size());
        }
        if (tick == firstPlayingTick) {
            run.firstPlayingPhases = phaseEvents(world);
        }
        run.invalid.add(tick, !isValid(world));
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            const PlayerState &player = playerOf(world, slot);
            if (!player.active) {
                continue;
            }
            if (tick == firstPlayingTick) {
                ++run.activeSlots;
                run.firstPlayingShooters += shotCount(world, slot) == 1 ? 1 : 0;
                run.firstPlayingMagazines += magOf(world, slot) == weapon.magazine - 1 ? 1 : 0;
            }
            run.wrongMagazine.add(tick,
                                  magOf(world, slot) < 0 || magOf(world, slot) > weapon.magazine);
            run.wrongReloadTimer.add(tick, player.reloadTimer < 0 ||
                                               player.reloadTimer > weapon.reloadTicks);
            run.wrongRecoil.add(tick, std::abs(player.recoilOffset.pitch) > weapon.recoilMax ||
                                          std::abs(player.recoilOffset.yaw) > weapon.recoilMax);
        }
        if (tick % 1000 == 0) {
            run.hashes.push_back(world.hash());
        }
    }
    if (run.lastTick % 1000 != 0) {
        run.hashes.push_back(world.hash());
    }
    run.lastTickPhases = phaseEvents(world);
    run.lastPhase = world.state().phase;
    run.lastResult = world.state().lastResult;
    return run;
}

// Criteria A6 and A7 share one pair of runs (choice 12 of plan.md).
const std::array<SmokeRun, 2> &smokeRuns() {
    static const std::array<SmokeRun, 2> runs = [] {
        const MapData map = arenaMap();
        return std::array<SmokeRun, 2>{smokeRun(map), smokeRun(map)};
    }();
    return runs;
}

} // namespace

// Criterion A6, the smoke test of milestone 3, and the worry "the round on arena01 never reaches a
// result". The magazine of M - 1 after the first shot is an addition to plan.md: it follows from
// "a shot takes 1".
TEST_CASE("smoke: one scripted round on arena01 runs from the freeze to a round result") {
    const MatchConfig config;
    const SmokeRun &run = smokeRuns()[0];

    // The freeze.
    CHECK(run.firstTickPhases == "Freeze");
    CHECK(run.freezeShots == 0);

    // The first Playing tick: every active slot fires.
    REQUIRE(run.lastTick > config.freezeTicks);
    CHECK(run.activeSlots == config.teamSize * kTeamCount);
    CHECK(run.firstPlayingPhases == "Playing");
    CHECK(run.firstPlayingShooters == run.activeSlots);
    CHECK(run.firstPlayingMagazines == run.activeSlots);

    // The result.
    CAPTURE(run.lastTick);
    CHECK(run.lastPhase == MatchPhase::RoundEnd);
    CHECK(run.lastTickPhases == "RoundEnd");
    CHECK(run.lastResult != RoundResult::None);

    // Every tick.
    CAPTURE(run.invalid.firstTick);
    CHECK(run.invalid.count == 0);
    CAPTURE(run.wrongMagazine.firstTick);
    CHECK(run.wrongMagazine.count == 0);
    CAPTURE(run.wrongReloadTimer.firstTick);
    CHECK(run.wrongReloadTimer.count == 0);
    CAPTURE(run.wrongRecoil.firstTick);
    CHECK(run.wrongRecoil.count == 0);
}

// Criterion A7, and the worry "two equal runs differ".
TEST_CASE("smoke: two equal runs of the round give equal hashes") {
    const SmokeRun &first = smokeRuns()[0];
    const SmokeRun &second = smokeRuns()[1];

    CHECK(second.hashAtLoad == first.hashAtLoad);
    CHECK(second.lastTick == first.lastTick);
    REQUIRE(second.hashes.size() == first.hashes.size());
    REQUIRE_FALSE(first.hashes.empty());
    std::size_t firstDifference = first.hashes.size();
    for (std::size_t i = first.hashes.size(); i-- > 0;) {
        if (first.hashes[i] != second.hashes[i]) {
            firstDifference = i;
        }
    }
    CAPTURE(firstDifference); // an index of `hashes`
    CHECK(firstDifference == first.hashes.size());

    // The round did change the state.
    CHECK(first.hashes.back() != first.hashAtLoad);
}
