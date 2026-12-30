#include "drafts.h"

#include "app/match.h"
#include "app/options.h"
#include "sim/match_config.h"
#include "sim/world.h"

#include "acceptance/T23-headless-matches/chain.h"

#include <algorithm>
#include <set>

using namespace p341;
using namespace drafts;

namespace {

// The character of each slot in the config of a new match on the field map.
Ids charactersOf(const Options &options, std::uint64_t seed, bool hasHuman) {
    Match match;
    const MatchStart start = match.start(options, runs::kFieldDir, seed, hasHuman);
    INFO(start.message);
    REQUIRE(start.ok);
    const auto &characters = match.world().config().characters;
    return {std::begin(characters), std::end(characters)};
}

} // namespace

// Criterion R6 (PLAN 15 "Auto-draft", ADR 6.10, decision 139), and the worry "the match uses the
// picks but not the full draft". The list of one team is the picks of the other one, so a draft
// that avoids the given characters shows.
TEST_CASE("match: 10 different characters from the full draft and a list for one team changes "
          "nothing for the other (5 seeds)") {
    Options options;
    options.map = "field"; // the other options keep their defaults
    REQUIRE(options.teamSize == kMaxTeamSize);
    for (std::uint64_t seed = 1; seed <= 5; ++seed) {
        CAPTURE(seed);
        const DraftState draft =
            autoDraft(seed, options.teamSize, MatchConfig{}.bansPerTeam, characterTable());
        const auto slots = draftCharacters(draft, kNone);
        const Ids teamA(slots.begin(), slots.begin() + kMaxTeamSize);
        const Ids teamB(slots.begin() + kMaxTeamSize, slots.end());

        const Ids bots = charactersOf(options, seed, false);
        CHECK(textOf(bots) == textOf(slots));
        CHECK(std::set<std::uint8_t>(bots.begin(), bots.end()).size() == std::size_t{kMaxPlayers});
        CHECK(std::ranges::count(bots, kNone) == 0);
        CHECK(textOf(charactersOf(options, seed, true)) == textOf(slots));

        Options listA = options;
        listA.charactersA = teamB;
        CHECK(textOf(charactersOf(listA, seed, false)) == textOf(teamB) + " " + textOf(teamB));
        Options listB = options;
        listB.charactersB = teamA;
        CHECK(textOf(charactersOf(listB, seed, false)) == textOf(teamA) + " " + textOf(teamA));
    }
}
