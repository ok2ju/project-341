#include <doctest/doctest.h>

#include "app/headless.h"
#include "app/match.h"
#include "app/options.h"

#include "loadout.h"

#include "acceptance/T23-headless-matches/chain.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

using namespace p341;
using namespace loadout;
using runs::kFieldDir;
using weapons::sameRng;

namespace {

using Characters = std::array<std::uint8_t, kMaxPlayers>; // one ID per slot, kNone = no player

DraftState draftOf(std::uint64_t seed, int teamSize) {
    return autoDraft(seed, teamSize, MatchConfig{}.bansPerTeam, characterTable());
}

// The picks of `draft` for team A and team B. A list that is not empty replaces those of its team.
Characters expectedOf(const DraftState &draft, const std::vector<std::uint8_t> &listA,
                      const std::vector<std::uint8_t> &listB) {
    Characters expected;
    expected.fill(kNone);
    for (std::size_t index = 0; index < std::size_t{kMaxTeamSize}; ++index) {
        expected[index] = draft.picks[0][index];
        expected[index + kMaxTeamSize] = draft.picks[1][index];
        if (!listA.empty()) {
            expected[index] = index < listA.size() ? listA[index] : kNone;
        }
        if (!listB.empty()) {
            expected[index + kMaxTeamSize] = index < listB.size() ? listB[index] : kNone;
        }
    }
    return expected;
}

// Starts a match on the field map and checks the config and the state against `expected`. Returns
// the generator of the world.
Pcg32 checkStart(const Options &options, std::uint64_t seed, bool hasHuman,
                 const Characters &expected) {
    Match match;
    const MatchStart start = match.start(options, kFieldDir, seed, hasHuman);
    INFO(start.message);
    REQUIRE(start.ok);
    const World &world = match.world();
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        CAPTURE(slot);
        const int wanted = expected[static_cast<std::size_t>(slot)];
        CHECK(int{world.config().characters[slot]} == wanted);
        CHECK(int{players::playerOf(world, slot).character} == wanted);
        CHECK(players::playerOf(world, slot).active == (wanted != int{kNone}));
    }
    return world.state().rng;
}

} // namespace

// Criterion R12 (PLAN 15 "Auto-draft", decision 139), and the worries "one list changes the picks
// of the other team", "--chars-b goes to team A" and "the auto-draft draws from the world generator
// and changes the match". The loop needs a seed whose picks differ from both lists.
TEST_CASE("match: a team without a list has the picks of the auto-draft and a team with a list has "
          "the list (4 seeds and 4 kinds of command line)") {
    const int teamSize = 2;
    const std::vector<std::uint8_t> listA{bolt(), mast()};
    const std::vector<std::uint8_t> listB{mast(), bolt()};
    int differentA = 0;
    int differentB = 0;
    for (std::uint64_t seed = 1; seed <= 4; ++seed) {
        CAPTURE(seed);
        const DraftState draft = draftOf(seed, teamSize);
        const Characters drafted = expectedOf(draft, {}, {});
        differentA += drafted != expectedOf(draft, listA, {}) ? 1 : 0;
        differentB += drafted != expectedOf(draft, {}, listB) ? 1 : 0;

        Options options = runs::optionsOf("field", teamSize, 0);
        const Pcg32 rng = checkStart(options, seed, false, drafted);
        options.charactersA = listA;
        checkStart(options, seed, false, expectedOf(draft, listA, {}));
        options.charactersB = listB;
        const Pcg32 listRng = checkStart(options, seed, false, expectedOf(draft, listA, listB));
        options.charactersA.clear();
        checkStart(options, seed, false, expectedOf(draft, {}, listB));

        // The world has the generator of a world that no draft came before.
        CHECK(sameRng(rng, listRng));
        CHECK(sameRng(rng, pcg32Seed(seed, 0)));
    }
    REQUIRE(differentA > 0);
    REQUIRE(differentB > 0);
}

// Criterion R12, the full teams and `--bots 0`: a solo match has one character, in slot 0.
TEST_CASE("match: a 5v5 match has 10 drafted characters and a solo match has one") {
    const std::uint64_t seed = 7;
    Options options = runs::optionsOf("field", kMaxTeamSize, 0);
    checkStart(options, seed, false, expectedOf(draftOf(seed, kMaxTeamSize), {}, {}));

    options.solo = true;
    Characters solo;
    solo.fill(kNone);
    solo[0] = draftOf(seed, kMaxTeamSize).picks[0][0];
    checkStart(options, seed, true, solo);
    for (const std::uint8_t character : {bolt(), mast()}) {
        options.charactersA = {character};
        solo[0] = character;
        checkStart(options, seed, true, solo);
    }
}

// Criterion R12, the headless chain (PLAN 11), and the worry "the next match of a headless run
// keeps the first draft". The run ends in the first tick of its second match, whose hash holds the
// characters. The two drafts differ.
TEST_CASE("match: the second match of a headless run has the draft of its own seed") {
    const Options shortMatch = runs::shortMatches(0);
    std::uint64_t seed = runs::kSeed;
    const std::uint64_t lastSeed = seed + 50;
    while (seed < lastSeed &&
           draftOf(seed, shortMatch.teamSize) == draftOf(seed + 1, shortMatch.teamSize)) {
        ++seed;
    }
    REQUIRE(seed < lastSeed);

    runs::Chain chain(shortMatch, kFieldDir, seed);
    const MatchConfig defaults;
    const std::int64_t mostTicks =
        defaults.freezeTicks + defaults.roundLimitTicks + defaults.roundEndTicks;
    while (!chain.hasEnded() && chain.report().ticks < mostTicks) {
        chain.tick();
    }
    REQUIRE(chain.hasEnded());
    chain.tick();
    const HeadlessReport expected = chain.report();
    REQUIRE(expected.winners.size() == 1U);
    REQUIRE(chain.match().world().state().tick == 1U);
    const Characters second = expectedOf(draftOf(seed + 1, shortMatch.teamSize), {}, {});
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        CAPTURE(slot);
        CHECK(int{chain.match().world().config().characters[slot]} ==
              int{second[static_cast<std::size_t>(slot)]});
    }

    const HeadlessReport report = runs::run(runs::shortMatches(expected.ticks), kFieldDir, seed);
    runs::checkCounts(report, expected);
}
