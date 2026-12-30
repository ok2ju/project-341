#include "newcomers.h"

#include "app/headless.h"
#include "app/match.h"
#include "app/options.h"
#include "bots/bot_team.h"

#include "acceptance/T21-decisions-and-round-plan/decide.h"
#include "acceptance/T23-headless-matches/chain.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;
using namespace newcomers;
using runs::Chain;

// Criterion A3. The lists and the limits are those of the design and of the match test of T23.

namespace {

constexpr std::int64_t kMatchTicks = 75000; // PLAN 12, T23
constexpr std::int64_t kFewestKills = 20;   // PLAN 12, T23
constexpr std::int64_t kFewestPoints = 5;   // PLAN 12, T23
constexpr std::int64_t kStuckLimit = 20;    // PLAN 9: each run counts fewer

std::vector<std::uint8_t> teamOfNames(std::initializer_list<std::string_view> names) {
    std::vector<std::uint8_t> team;
    for (const std::string_view name : names) {
        team.push_back(loadout::idOf(name));
    }
    return team;
}

// How often each ID came as the `param` of an event.
struct Counts {
    std::array<int, 256> counts{};

    void add(const GameEvent &event) { ++counts[event.param]; }

    std::string text(std::size_t size) const {
        std::string line;
        for (std::size_t id = 0; id < size; ++id) {
            line += " " + std::to_string(counts[id]);
        }
        return line;
    }
};

using Names = std::initializer_list<std::string_view>;

void runMatch(Names teamA, Names teamB, std::uint64_t seed) {
    Options options;
    options.charactersA = teamOfNames(teamA);
    options.charactersB = teamOfNames(teamB);
    REQUIRE(options.teamSize == static_cast<int>(options.charactersA.size()));
    Chain chain(options, P341_ASSET_DIR, seed);
    Chain second(options, P341_ASSET_DIR, seed);
    REQUIRE(chain.match().world().config().skillsOn);
    Counts skillUses;
    Counts weaponKills;
    int invalidTicks = 0;
    int ownDeaths = 0; // by own splash
    for (std::int64_t tick = 0; tick < kMatchTicks; ++tick) {
        chain.tick();
        second.tick();
        const World &world = chain.match().world();
        invalidTicks += isValid(world) ? 0 : 1;
        for (const GameEvent &event : world.events()) {
            if (event.type == EventType::SkillUse) {
                skillUses.add(event);
            } else if (event.type == EventType::Death) {
                if (event.other == event.player) {
                    ++ownDeaths;
                } else {
                    weaponKills.add(event);
                }
            }
        }
    }
    const HeadlessReport report = chain.report();
    CHECK(invalidTicks == 0);
    CHECK(report.kills[0] + report.kills[1] >= kFewestKills);
    CHECK(report.rounds[0] + report.rounds[1] >= kFewestPoints);
    CHECK(report.stuck < kStuckLimit);
    CHECK(chain.match().world().hash() == second.match().world().hash());
    MESSAGE("seed " << seed << ": " << report.kills[0] + report.kills[1] << " kills, "
                    << report.rounds[0] + report.rounds[1] << " rounds, " << report.stuck
                    << " stuck events, uses by skill ID:" << skillUses.text(skillTable().size())
                    << ", " << ownDeaths << " deaths by own splash, kills by weapon ID:"
                    << weaponKills.text(weaponTable().size()));
}

// The two pairs of the design: each new character plays on both teams, and all twelve play.
void runFirstPair(std::uint64_t seed) {
    runMatch({"Pike", "Dune", "Rook", "Vale", "Ember"}, {"Quill", "Bolt", "Mast", "Kite", "Wren"},
             seed);
}
void runSecondPair(std::uint64_t seed) {
    runMatch({"Quill", "Flint", "Moss", "Wren", "Bolt"}, {"Pike", "Dune", "Rook", "Vale", "Ember"},
             seed);
}

} // namespace

// One case for each run, so that they run side by side.
TEST_CASE("match: the first pair of teams fights on arena01 with seed 1" *
          doctest::test_suite("slow")) {
    runFirstPair(1);
}
TEST_CASE("match: the first pair of teams fights on arena01 with seed 2" *
          doctest::test_suite("slow")) {
    runFirstPair(2);
}
TEST_CASE("match: the first pair of teams fights on arena01 with seed 3" *
          doctest::test_suite("slow")) {
    runFirstPair(3);
}
TEST_CASE("match: the second pair of teams fights on arena01 with seed 1" *
          doctest::test_suite("slow")) {
    runSecondPair(1);
}
TEST_CASE("match: the second pair of teams fights on arena01 with seed 2" *
          doctest::test_suite("slow")) {
    runSecondPair(2);
}
TEST_CASE("match: the second pair of teams fights on arena01 with seed 3" *
          doctest::test_suite("slow")) {
    runSecondPair(3);
}
