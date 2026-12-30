#include "drafts.h"

#include <limits>
#include <string>

using namespace p341;
using namespace drafts;

// Criterion A2 (PLAN 15 "Functions", Apply), and the worries "a ban of the other team can still be
// picked", "a refused choice still changes the draft or uses up the turn" and "a finished draft
// accepts one more character". Each row tries all 256 values of a character ID.
TEST_CASE("apply: only a free character of the roster is accepted (table: 9 drafts and both coin "
          "results)") {
    struct Row {
        std::string name;
        int teamSize;
        int bansPerTeam;
        Ids choices; // of the turns before
        const char *accepted;
    };
    // The roster has the IDs 0 to 7. The first team chooses first.
    const Row rows[] = {
        {"the first ban", 2, 1, {}, "0 1 2 3 4 5 6 7"},
        {"a ban after a ban of the other team", 2, 1, {3}, "0 1 2 4 5 6 7"},
        {"a second ban of the same team", 2, 2, {3, 7}, "0 1 2 4 5 6"},
        {"the first pick after a ban of each team", 2, 1, {3, 7}, "0 1 2 4 5 6"},
        {"a pick after a pick of the other team", 2, 1, {3, 7, 0}, "1 2 4 5 6"},
        {"a second pick of the same team", 2, 1, {3, 7, 0, 5}, "1 2 4 6"},
        {"the last pick", 2, 1, {3, 7, 0, 5, 1}, "2 4 6"},
        {"a finished draft", 2, 1, {3, 7, 0, 5, 1, 6}, ""},
        {"a finished draft with no bans", 1, 0, {0, 1}, ""},
    };
    const Roster roster = equalRoster(8);
    for (int first = 0; first < kTeams; ++first) {
        CAPTURE(first);
        const std::uint64_t seed = seedWithFirst(first);
        for (const Row &row : rows) {
            CAPTURE(row.name);
            const DraftState draft =
                after(draftStart(seed, row.teamSize, row.bansPerTeam), roster, row.choices);
            const DraftState copy = draft;
            Ids accepted;
            for (int id = 0; id <= std::numeric_limits<std::uint8_t>::max(); ++id) {
                const auto character = static_cast<std::uint8_t>(id);
                if (draftApply(draft, roster, character).has_value()) {
                    accepted.push_back(character);
                }
            }
            CHECK(textOf(accepted) == row.accepted);
            CHECK(draft == copy);
        }
    }
}

// Criterion R3 (ADR 6.10): a choice goes behind the older ones of the team of the turn, and nothing
// else changes but the number of turns done.
TEST_CASE("apply: a choice joins the bans or the picks of its team and changes nothing else (both "
          "coin results)") {
    const Roster roster = equalRoster(8);
    const Ids choices = {7, 1, 4, 0, 6, 2, 5, 3}; // 2 bans per team, then 2 picks per team
    for (int first = 0; first < kTeams; ++first) {
        CAPTURE(first);
        const std::uint64_t seed = seedWithFirst(first);
        DraftState draft = draftStart(seed, 2, 2);
        CHECK(draft.seed == seed);
        CHECK(draft.turnCount == static_cast<int>(choices.size()));
        CHECK(draft.turnsDone == 0);
        CHECK(usedIn(draft).empty());

        for (const std::uint8_t character : choices) {
            CAPTURE(draft.turnsDone);
            const DraftState copy = draft;
            const DraftTurn turn = draftTurn(draft);
            const std::optional<DraftState> next = draftApply(draft, roster, character);
            CHECK(draft == copy);
            REQUIRE(next.has_value());

            DraftState expected = copy;
            const auto team = static_cast<std::size_t>(turn.team);
            std::span<std::uint8_t> list = expected.picks[team];
            if (turn.action == DraftAction::Ban) {
                list = expected.bans[team];
            }
            const int filled = filledOf(list);
            REQUIRE(filled >= 0);
            REQUIRE(filled < static_cast<int>(list.size()));
            list[static_cast<std::size_t>(filled)] = character;
            ++expected.turnsDone;
            CHECK(*next == expected);
            draft = *next;
        }

        const auto one = static_cast<std::size_t>(first);
        const std::size_t two = 1 - one;
        CHECK(textOf(draft.bans[one]) == "7 4 - - -");
        CHECK(textOf(draft.bans[two]) == "1 0 - - -");
        CHECK(textOf(draft.picks[one]) == "6 3 - - -");
        CHECK(textOf(draft.picks[two]) == "2 5 - - -");
    }
}
