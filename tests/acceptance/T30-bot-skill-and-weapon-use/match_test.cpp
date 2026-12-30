#include "botskills.h"

#include <doctest/doctest.h>

#include "app/headless.h"
#include "app/match.h"
#include "app/options.h"
#include "bots/bot_team.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include "acceptance/T23-headless-matches/chain.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using runs::Chain;

namespace {

// `players` players with Bolt and Mast in turn, `first` in the lowest slot.
std::vector<std::uint8_t> mixedTeam(std::uint8_t first, std::uint8_t second, int players) {
    std::vector<std::uint8_t> team;
    for (int i = 0; i < players; ++i) {
        team.push_back(i % 2 == 0 ? first : second);
    }
    return team;
}

Options mixedOptions(Options options) {
    options.charactersA = mixedTeam(loadout::bolt(), loadout::mast(), options.teamSize);
    options.charactersB = mixedTeam(loadout::mast(), loadout::bolt(), options.teamSize);
    return options;
}

int skillUses(const World &world) {
    return static_cast<int>(shots::eventsOf(world, EventType::SkillUse).size());
}

} // namespace

// Criterion R13. The skills, the weapon choice and the zoom draw no number from outside the seed.
TEST_CASE("match: two equal runs with skills give equal hashes") {
    constexpr int kPlayers = 3;                // per team
    constexpr int kTicks = 12 * kTickRate;     // 3 s of them are the freeze
    constexpr int kMostTicks = 40 * kTickRate; // when no skill was used before `kTicks`
    const Options options = mixedOptions(runs::optionsOf("field", kPlayers, kMostTicks));
    Chain first(options, runs::kFieldDir, runs::kSeed);
    Chain second(options, runs::kFieldDir, runs::kSeed);
    Chain other(options, runs::kFieldDir, runs::kSeed + 1);
    REQUIRE(first.match().world().config().skillsOn);
    int uses = 0;
    for (int tick = 0; tick < kTicks || (uses == 0 && tick < kMostTicks); ++tick) {
        first.tick();
        second.tick();
        other.tick();
        uses += skillUses(first.match().world());
    }
    CHECK(first.match().world().hash() == second.match().world().hash());
    CHECK(first.match().world().hash() != other.match().world().hash());
    CHECK(uses > 0);
}

// Criterion A7, the smoke test of milestone 5, decision 137. The limits are those of the match test
// of T23. The three seeds together use each skill (night choice 12).
TEST_CASE("smoke: bots use each skill of Bolt and Mast in three matches on arena01" *
          doctest::test_suite("slow")) {
    constexpr std::int64_t kSmokeTicks = 75000; // PLAN 12, T23
    constexpr std::int64_t kFewestKills = 20;   // PLAN 12, T23
    constexpr std::int64_t kFewestPoints = 5;   // PLAN 12, T23
    constexpr std::int64_t kStuckLimit = 20;    // PLAN 9: each run counts fewer
    constexpr std::uint64_t kLastSeed = 3;      // the seeds 1, 2 and 3
    const std::vector<skills::Skill> all = skills::allSkills();
    std::vector<int> uses(all.size(), 0); // over the three seeds
    const Options options = mixedOptions(Options{});
    for (std::uint64_t seed = 1; seed <= kLastSeed; ++seed) {
        CAPTURE(seed);
        Chain chain(options, P341_ASSET_DIR, seed);
        const MatchConfig &config = chain.match().world().config();
        REQUIRE(config.skillsOn);
        REQUIRE(config.teamSize == MatchConfig{}.teamSize);
        for (int team = 0; team < kTeamCount; ++team) {
            REQUIRE(chain.match().botTeam(team).difficulty() == decide::kDifficulty);
            REQUIRE(chain.match().botTeam(team).humanSlot() == -1);
        }
        std::vector<int> seedUses(all.size(), 0);
        int switches = 0;
        int invalidTicks = 0;
        for (std::int64_t tick = 0; tick < kSmokeTicks; ++tick) {
            chain.tick();
            const World &world = chain.match().world();
            invalidTicks += isValid(world) ? 0 : 1;
            for (const GameEvent &event : world.events()) {
                switches += event.type == EventType::WeaponSwitch ? 1 : 0;
                for (std::size_t i = 0; i < all.size(); ++i) {
                    seedUses[i] +=
                        event.type == EventType::SkillUse && event.param == all[i].id() ? 1 : 0;
                }
            }
        }
        const HeadlessReport report = chain.report();
        CHECK(invalidTicks == 0);
        CHECK(report.kills[0] + report.kills[1] >= kFewestKills);
        CHECK(report.rounds[0] + report.rounds[1] >= kFewestPoints);
        CHECK(report.stuck < kStuckLimit);
        std::string text;
        for (std::size_t i = 0; i < all.size(); ++i) {
            uses[i] += seedUses[i];
            text += ", " + all[i].name + " " + std::to_string(seedUses[i]);
        }
        MESSAGE("seed " << seed << ": " << report.kills[0] + report.kills[1] << " kills, "
                        << report.stuck << " stuck events, " << switches << " weapon switches"
                        << text);
    }
    for (std::size_t i = 0; i < all.size(); ++i) {
        CAPTURE(all[i].name);
        CHECK(uses[i] > 0);
    }
}
