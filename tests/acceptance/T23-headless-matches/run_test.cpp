#include <doctest/doctest.h>

#include "app/headless.h"
#include "app/match.h"
#include "app/options.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/world.h"

#include "chain.h"

#include <cstdint>
#include <optional>
#include <string>

using namespace p341;
using runs::Chain;
using runs::checkCounts;
using runs::kFieldDir;
using runs::kOwnDir;
using runs::kSeed;

namespace {

const MatchConfig kDefaults; // the config of every headless run

// The ticks of the longest round. It ends a loop that waits for a kill or for the end of a match.
// These matches take about 1200 ticks.
const std::int64_t kMostTicks =
    kDefaults.freezeTicks + kDefaults.roundLimitTicks + kDefaults.roundEndTicks;

void begin(Match &match, const Options &options, const char *assetDir, std::uint64_t seed) {
    const MatchStart start = match.start(options, assetDir, seed, false);
    INFO(start.message);
    REQUIRE(start.ok);
}

} // namespace

// Criterion R2.
TEST_CASE("run: no ticks give the hash of the start state and zeros") {
    Options options = runs::optionsOf("apart", 1, 0);
    Match match;
    begin(match, options, kOwnDir, kSeed);
    HeadlessReport expected;
    expected.hash = match.world().hash();

    for (const std::optional<std::int64_t> ticks :
         {std::optional<std::int64_t>(0), std::optional<std::int64_t>()}) {
        CAPTURE(ticks.has_value());
        options.ticks = ticks;
        const HeadlessReport report = runs::run(options, kOwnDir, kSeed);
        checkCounts(report, expected);
        CHECK(report.tickMsP50 == 0.0);
        CHECK(report.tickMsP99 == 0.0);
        CHECK(report.tickMsMax == 0.0);
    }
    CHECK(runs::run(options, kOwnDir, kSeed + 1).hash != expected.hash);
}

// Criterion R2: the run stops at the first kill, before the match ends. Criterion R5: `runs::run`
// checks the order of the times. No test in debug has a time limit.
TEST_CASE("run: a run that is shorter than a match has no winner and counts what happened") {
    Chain chain(runs::shortMatches(0), kFieldDir, kSeed);
    while (chain.killsOfMatch() == 0 && chain.report().ticks < kMostTicks) {
        chain.tick();
    }
    const HeadlessReport expected = chain.report();
    REQUIRE(expected.kills[0] + expected.kills[1] > 0);
    REQUIRE(expected.winners == "");

    const HeadlessReport report = runs::run(runs::shortMatches(expected.ticks), kFieldDir, kSeed);
    checkCounts(report, expected);
    CHECK(report.tickMsP50 > 0.0);
}

// Criterion R1. The run stops at the first kill of the third match, so the counts of two finished
// matches and of one that did not end are in the report.
TEST_CASE("run: the next match starts at once with the seed raised by 1 and the counts add up") {
    Chain chain(runs::shortMatches(0), kFieldDir, kSeed);
    while (chain.report().ticks < 3 * kMostTicks &&
           (chain.report().winners.size() < 2 || chain.hasEnded() || chain.killsOfMatch() == 0)) {
        chain.tick();
    }
    const HeadlessReport expected = chain.report();
    REQUIRE(expected.winners.size() == 2);
    REQUIRE(chain.killsOfMatch() > 0);
    REQUIRE(chain.match().world().state().tick < static_cast<std::uint64_t>(expected.ticks));

    checkCounts(runs::run(runs::shortMatches(expected.ticks), kFieldDir, kSeed), expected);
}

// Criterion R1, the ticks around the end of a match. `runHeadlessMatch` of T22 finds the end.
TEST_CASE("run: a match counts as finished on the exact tick of its end") {
    const Options options = runs::shortMatches(0);
    Match first;
    begin(first, options, kFieldDir, kSeed);
    const HeadlessResult end = runHeadlessMatch(first, kMostTicks);
    REQUIRE(end.valid);
    REQUIRE(end.winner != -1);
    const std::string winner = end.winner == 0 ? "a" : "b";
    Match second;
    begin(second, options, kFieldDir, kSeed + 1);
    REQUIRE(runHeadlessMatch(second, 1).ticks == 1);

    const HeadlessReport before = runs::run(runs::shortMatches(end.ticks - 1), kFieldDir, kSeed);
    CHECK(before.ticks == end.ticks - 1);
    CHECK(before.winners == "");
    CHECK(before.rounds[0] + before.rounds[1] == 1); // the point came before `RoundEnd` was over

    const HeadlessReport exact = runs::run(runs::shortMatches(end.ticks), kFieldDir, kSeed);
    CHECK(exact.ticks == end.ticks);
    CHECK(exact.winners == winner);
    CHECK(exact.hash == first.world().hash());

    const HeadlessReport after = runs::run(runs::shortMatches(end.ticks + 1), kFieldDir, kSeed);
    CHECK(after.ticks == end.ticks + 1);
    CHECK(after.winners == winner);
    CHECK(after.hash == second.world().hash());
    CHECK(after.rounds[0] + after.rounds[1] == 1);
}

// Criterion R1, the draws. On `apart` no player meets another one or gets into the zone, so each
// round ends in a draw at its limit. The run stops in the middle of the second `RoundEnd`: two
// draws in a row are two, although the result of the last round does not change.
TEST_CASE("run: each draw counts once and does not finish a match") {
    const std::int64_t decided = kDefaults.freezeTicks + kDefaults.roundLimitTicks;
    const std::int64_t ticks =
        decided + kDefaults.roundEndTicks + decided + (kDefaults.roundEndTicks / 2);
    Options options = runs::optionsOf("apart", 1, ticks);
    options.roundsToWin = 1;
    const HeadlessReport report = runs::run(options, kOwnDir, kSeed);
    CHECK(report.ticks == ticks);
    CHECK(report.draws == 2);
    CHECK(report.winners == "");
    CHECK(report.rounds[0] == 0);
    CHECK(report.rounds[1] == 0);
    CHECK(report.kills[0] == 0);
    CHECK(report.kills[1] == 0);
    CHECK(report.invalid == 0);
}
