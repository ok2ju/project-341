#include <doctest/doctest.h>

#include "app/headless.h"
#include "app/match.h"
#include "app/options.h"
#include "bots/bot.h"
#include "bots/nav_graph.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include "chain.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>

using namespace p341;
using runs::Chain;

namespace {

constexpr std::int64_t kSmokeTicks = 75000; // PLAN 12, T23
constexpr std::int64_t kFewestKills = 20;   // PLAN 12, T23
constexpr std::int64_t kFewestPoints = 5;   // PLAN 12, T23
constexpr std::int64_t kStuckLimit = 20;    // PLAN 9: each run counts fewer
constexpr int kSmokeDifficulty = 3;         // PLAN 9
constexpr std::uint64_t kLastSeed = 3;      // the seeds 1, 2 and 3

constexpr float kArriveDistance = 24.0f; // plan.md, the terms of the tests
constexpr int kLongTripTicks = 1875;     // plan.md, 15 s

// Counts the trips of all bots and the long ones, by the terms of plan.md.
class Trips {
  public:
    // Call it after each tick.
    void add(const Match &match) {
        const WorldState &state = match.world().state();
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            const PlayerState &player = state.players[static_cast<std::size_t>(slot)];
            Trip &trip = current[static_cast<std::size_t>(slot)];
            const int claim = match.botTeam(teamOf(slot)).claim(slot);
            if (state.phase != MatchPhase::Playing || !player.alive || claim < 0 ||
                !leadsToClaim(match.bot(slot).goal().kind)) {
                trip = Trip{};
                continue;
            }
            if (claim != trip.node) {
                trip = Trip{.node = claim};
                ++count;
            }
            const glm::vec3 node = match.navGraph().nodes[static_cast<std::size_t>(claim)].origin;
            trip.hasArrived =
                trip.hasArrived || glm::distance(node, player.origin) <= kArriveDistance;
            if (!trip.hasArrived && ++trip.ticks == kLongTripTicks) {
                ++longCount;
            }
        }
    }

    int all() const { return count; }
    int longOnes() const { return longCount; }

  private:
    struct Trip {
        int node = -1;
        int ticks = 0; // without an arrival
        bool hasArrived = false;
    };

    static bool leadsToClaim(GoalKind kind) {
        return kind == GoalKind::Zone || kind == GoalKind::Help || kind == GoalKind::LanePost ||
               kind == GoalKind::Chase;
    }

    std::array<Trip, kMaxPlayers> current;
    int count = 0;
    int longCount = 0;
};

// The rules of a normal match: the default config and ten bots of difficulty 3.
void requireDefaultMatch(const Match &match) {
    const MatchConfig expected;
    const MatchConfig &config = match.world().config();
    REQUIRE(config.teamSize == expected.teamSize);
    REQUIRE(config.roundsToWin == expected.roundsToWin);
    REQUIRE(config.freezeTicks == expected.freezeTicks);
    REQUIRE(config.zoneWinTicks == expected.zoneWinTicks);
    REQUIRE(config.roundLimitTicks == expected.roundLimitTicks);
    REQUIRE_FALSE(config.solo);
    for (int team = 0; team < kTeamCount; ++team) {
        REQUIRE(match.botTeam(team).difficulty() == kSmokeDifficulty);
        REQUIRE(match.botTeam(team).humanSlot() == -1);
    }
}

} // namespace

// Criterion A1, the smoke test of milestone 4. The second run of each seed is the loop of `Chain`.
// The long trips have no limit (answer 1): criterion R7 reads the printed lines.
TEST_CASE("smoke: ten bots play 75000 ticks on arena01 and a second run repeats each seed" *
          doctest::test_suite("slow")) {
    Options options;
    options.ticks = kSmokeTicks;
    std::set<std::uint64_t> hashes;
    for (std::uint64_t seed = 1; seed <= kLastSeed; ++seed) {
        CAPTURE(seed);
        const HeadlessReport report = runs::run(options, P341_ASSET_DIR, seed);
        CHECK(report.ticks == kSmokeTicks);
        CHECK(report.invalid == 0);
        CHECK(report.kills[0] + report.kills[1] >= kFewestKills);
        CHECK(report.rounds[0] + report.rounds[1] >= kFewestPoints);
        CHECK(report.stuck < kStuckLimit);
        hashes.insert(report.hash);

        Chain chain(options, P341_ASSET_DIR, seed);
        requireDefaultMatch(chain.match());
        Trips trips;
        for (std::int64_t tick = 0; tick < kSmokeTicks; ++tick) {
            chain.tick();
            trips.add(chain.match());
        }
        runs::checkCounts(report, chain.report());
        CHECK(trips.all() > 0);
        MESSAGE("seed " << seed << ": " << report.stuck << " stuck events");
        MESSAGE("seed " << seed << ": " << trips.longOnes() << " of " << trips.all()
                        << " trips over 15 s");
    }
    CHECK(hashes.size() == kLastSeed);
}

// Criterion R1 with many matches: both teams win some, the kills of the teams differ, and stuck
// events fall into finished matches. In debug this run is too long.
TEST_CASE("run: the counts of many short matches with ten bots add up" *
          doctest::test_suite("slow")) {
    constexpr std::int64_t kTicks = 100000; // about 25 matches
    Options options = runs::optionsOf("field", kMaxTeamSize, kTicks);
    options.roundsToWin = 1;
    Chain chain(options, runs::kFieldDir, runs::kSeed);
    for (std::int64_t tick = 0; tick < kTicks; ++tick) {
        chain.tick();
    }
    const HeadlessReport expected = chain.report();
    REQUIRE(expected.winners.find('a') != std::string::npos);
    REQUIRE(expected.winners.find('b') != std::string::npos);
    MESSAGE("winners " << expected.winners << ", kills " << expected.kills[0] << " and "
                       << expected.kills[1] << ", stuck events " << expected.stuck);
    runs::checkCounts(runs::run(options, runs::kFieldDir, runs::kSeed), expected);
}
