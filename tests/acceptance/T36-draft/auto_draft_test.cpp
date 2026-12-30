#include "drafts.h"

#include "sim/match_config.h"

#include <algorithm>
#include <cmath>
#include <set>

using namespace p341;
using namespace drafts;

namespace {

int defaultBans() { return MatchConfig{}.bansPerTeam; }

// The rows that a full draft needs (PLAN 15 "Auto-draft").
int fullSize(int teamSize, int bansPerTeam) { return (2 * teamSize) + (2 * bansPerTeam); }

bool hasDuplicate(const DraftState &draft) {
    const Ids used = usedIn(draft);
    return std::set<std::uint8_t>(used.begin(), used.end()).size() != used.size();
}

// True when the draft is done, each team has these numbers of bans and picks, and each character is
// a row of the roster.
bool isComplete(const DraftState &draft, int teamSize, int bansPerTeam, std::size_t rosterSize) {
    bool isRight = draftTurn(draft).action == DraftAction::Done;
    for (std::size_t team = 0; team < std::size_t{kTeams}; ++team) {
        isRight = isRight && filledOf(draft.bans[team]) == bansPerTeam &&
                  filledOf(draft.picks[team]) == teamSize;
    }
    for (const std::uint8_t id : usedIn(draft)) {
        isRight = isRight && id < rosterSize;
    }
    return isRight;
}

// The draft in which `draftBotChoice` makes every choice. With `isMixed` every second choice is the
// free character with the highest ID, as a human could make it.
DraftState playedOut(std::uint64_t seed, int teamSize, int bansPerTeam, const Roster &roster,
                     bool isMixed) {
    DraftState draft = draftStart(seed, teamSize, bansPerTeam);
    for (int turn = 0; turn < fullSize(teamSize, bansPerTeam); ++turn) {
        std::uint8_t choice = draftBotChoice(draft, roster);
        if (isMixed && turn % 2 == 0) {
            const Ids used = usedIn(draft);
            choice = static_cast<std::uint8_t>(roster.size() - 1);
            while (std::ranges::count(used, choice) > 0) {
                --choice;
            }
        }
        draft = after(draft, roster, {choice});
    }
    REQUIRE(draftTurn(draft).action == DraftAction::Done);
    return draft;
}

} // namespace

// Criterion A6 (PLAN 15 "Rules"), with the roster of the game.
TEST_CASE("auto-draft: the full roster gives bans and no character twice (5 team sizes and 1000 "
          "seeds)") {
    const auto roster = characterTable();
    const int bans = defaultBans();
    REQUIRE(static_cast<int>(roster.size()) >= fullSize(kMaxTeamSize, bans));
    for (int teamSize = 1; teamSize <= kMaxTeamSize; ++teamSize) {
        CAPTURE(teamSize);
        int incomplete = 0;
        int duplicates = 0;
        for (std::uint64_t seed = 0; seed < 1000; ++seed) {
            const DraftState draft = autoDraft(seed, teamSize, bans, roster);
            incomplete += isComplete(draft, teamSize, bans, roster.size()) ? 0 : 1;
            duplicates += hasDuplicate(draft) ? 1 : 0;
        }
        CHECK(incomplete == 0);
        CHECK(duplicates == 0);
    }
}

// PLAN 15 "Functions": the auto-draft runs every turn with the bot choice for both teams.
TEST_CASE("auto-draft: it is the draft in which the bot captain makes every choice (5 team sizes "
          "and 100 seeds)") {
    const Roster roster = rosterOf(
        {1.0f, 2.0f, 3.0f, 4.0f, 0.0f, 1.0f, 1.0f, 2.0f, 2.0f, 1.0f, 1.0f, 2.0f, 5.0f, 1.0f});
    for (int teamSize = 1; teamSize <= kMaxTeamSize; ++teamSize) {
        CAPTURE(teamSize);
        int different = 0;
        for (std::uint64_t seed = 0; seed < 100; ++seed) {
            const DraftState draft = autoDraft(seed, teamSize, defaultBans(), roster);
            different += draft == playedOut(seed, teamSize, defaultBans(), roster, false) ? 0 : 1;
        }
        CHECK(different == 0);
    }
}

// Criterion A4 (PLAN 15 "Functions": pure functions). The second pass runs in the other order and
// with a copy of the roster, so a generator that lives longer than one call shows.
TEST_CASE("auto-draft: equal seeds give equal drafts and different seeds do not (table: a full "
          "roster and a small one and a draft with given choices)") {
    struct Row {
        std::string name;
        int rosterSize;
        bool isMixed;
    };
    const Row rows[] = {
        {"the auto-draft of a full roster", 12, false},
        {"the auto-draft of a small roster", 3, false},
        {"every second choice is given", 12, true},
    };
    constexpr int kSome = 100;
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const Roster roster = equalRoster(row.rosterSize);
        const Roster copy = equalRoster(row.rosterSize);
        const auto run = [&row](int seed, const Roster &characters) {
            const auto matchSeed = static_cast<std::uint64_t>(seed);
            return row.isMixed ? playedOut(matchSeed, kMaxTeamSize, 1, characters, true)
                               : autoDraft(matchSeed, kMaxTeamSize, 1, characters);
        };
        std::vector<DraftState> results;
        std::set<Ids> different; // without the seed, which is a field of the draft
        for (int seed = 0; seed < kSome; ++seed) {
            results.push_back(run(seed, roster));
            different.insert(usedIn(results.back()));
        }
        int unequal = 0;
        for (int seed = kSome - 1; seed >= 0; --seed) {
            unequal += run(seed, copy) == results[static_cast<std::size_t>(seed)] ? 0 : 1;
        }
        CHECK(unequal == 0);
        CHECK(different.size() > 1U);
    }
}

// Criterion R4 (PLAN 15 "Auto-draft"), and the worry "11 rows run a full draft or 12 rows do not at
// team size 5". The draft of a small roster has no turns, and `app` reads its slots through
// `draftCharacters` too (ADR 6.10).
TEST_CASE("auto-draft: one row fewer than a full draft needs gives no bans and allows duplicates "
          "(table: 5 team sizes and 3 numbers of bans)") {
    constexpr std::uint64_t kSome = 200;
    for (const int bans : {0, defaultBans(), defaultBans() + 1}) {
        CAPTURE(bans);
        for (int teamSize = 1; teamSize <= kMaxTeamSize; ++teamSize) {
            CAPTURE(teamSize);
            const Roster enough = equalRoster(fullSize(teamSize, bans));
            const Roster small = equalRoster(fullSize(teamSize, bans) - 1);
            int incomplete = 0;
            int duplicates = 0;
            int incompleteSmall = 0;
            int duplicatesSmall = 0;
            int withTurns = 0;
            int wrongSlots = 0;
            for (std::uint64_t seed = 0; seed < kSome; ++seed) {
                const DraftState full = autoDraft(seed, teamSize, bans, enough);
                incomplete += isComplete(full, teamSize, bans, enough.size()) ? 0 : 1;
                duplicates += hasDuplicate(full) ? 1 : 0;
                const DraftState loose = autoDraft(seed, teamSize, bans, small);
                incompleteSmall += isComplete(loose, teamSize, 0, small.size()) ? 0 : 1;
                duplicatesSmall += hasDuplicate(loose) ? 1 : 0;
                withTurns += loose.turnCount == 0 ? 0 : 1;
                Ids slots(loose.picks[0].begin(), loose.picks[0].end());
                slots.insert(slots.end(), loose.picks[1].begin(), loose.picks[1].end());
                wrongSlots += textOf(draftCharacters(loose, kNone)) == textOf(slots) ? 0 : 1;
            }
            CHECK(incomplete == 0);
            CHECK(duplicates == 0);
            CHECK(incompleteSmall == 0);
            CHECK(duplicatesSmall > 0);
            CHECK(withTurns == 0);
            CHECK(wrongSlots == 0);
        }
    }
}

// Criterion R5 (plan.md, Interface), and the worry "weights of 0 make the auto-draft hang". When
// every free row has weight 0, each one has the same chance.
TEST_CASE("auto-draft: weights of 0 do not block it (table: no row with a weight and one row with "
          "one) (10000 seeds)") {
    constexpr std::size_t kRows = 12;
    constexpr std::uint8_t kHeavy = 7;
    for (const bool hasHeavy : {false, true}) {
        CAPTURE(hasHeavy);
        std::vector<float> weights(kRows, 0.0f);
        weights[kHeavy] = hasHeavy ? 1.0f : 0.0f;
        const Roster roster = rosterOf(weights);
        int incomplete = 0;
        int duplicates = 0;
        int heavyFirst = 0;
        std::array<int, kRows> counts{}; // of the first ban, or of the second one with a heavy row
        for (int seed = 0; seed < kSeeds; ++seed) {
            const auto matchSeed = static_cast<std::uint64_t>(seed);
            const DraftState draft = autoDraft(matchSeed, kMaxTeamSize, 1, roster);
            const bool isRight = isComplete(draft, kMaxTeamSize, 1, roster.size());
            incomplete += isRight ? 0 : 1;
            duplicates += hasDuplicate(draft) ? 1 : 0;
            const std::size_t first = draftTurn(draftStart(matchSeed, kMaxTeamSize, 1)).team;
            REQUIRE(first < draft.bans.size());
            heavyFirst += draft.bans[first][0] == kHeavy ? 1 : 0;
            if (isRight) {
                ++counts[draft.bans[hasHeavy ? 1 - first : first][0]];
            }
        }
        REQUIRE(incomplete == 0);
        CHECK(duplicates == 0);
        if (hasHeavy) {
            CHECK(heavyFirst == kSeeds);
        }
        const double wanted = 1.0 / static_cast<double>(hasHeavy ? kRows - 1 : kRows);
        for (std::size_t id = 0; id < kRows; ++id) {
            CAPTURE(id);
            const double share = static_cast<double>(counts[id]) / kSeeds;
            CAPTURE(share);
            CHECK(std::abs(share - (hasHeavy && id == kHeavy ? 0.0 : wanted)) <= kTolerance);
        }
    }
}
