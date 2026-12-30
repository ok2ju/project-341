#include "drafts.h"

#include <utility>

using namespace p341;
using namespace drafts;

// Criterion A5 (PLAN 15 "Captains", ADR 6.10), and the worries "the human's character is in slot 0
// and also in its old slot", "the picks of the second team land in slots 5 to 9 only when team B
// goes second" and "inactive slots get a character". The expected slots come from the choices that
// the test made, not from the fields of the draft.
TEST_CASE("result: the character of each slot (table: 5 team sizes and each character of the human "
          "and both coin results)") {
    constexpr int kRosterSize = 12;
    const Roster roster = equalRoster(kRosterSize);
    for (int first = 0; first < kTeams; ++first) {
        CAPTURE(first);
        const std::uint64_t seed = seedWithFirst(first);
        for (int teamSize = 1; teamSize <= kMaxTeamSize; ++teamSize) {
            CAPTURE(teamSize);
            DraftState draft = draftStart(seed, teamSize, 1);
            std::array<Ids, kTeams> picks;
            Ids banned;
            for (int turn = 0; turn < 2 + (2 * teamSize); ++turn) {
                // 3, 8, 1, 6 and so on: each character once, and not in rising order.
                const auto character = static_cast<std::uint8_t>(((turn * 5) + 3) % kRosterSize);
                const DraftTurn current = draftTurn(draft);
                REQUIRE(current.action != DraftAction::Done);
                (current.action == DraftAction::Ban ? banned : picks[current.team])
                    .push_back(character);
                draft = after(draft, roster, {character});
            }
            REQUIRE(draftTurn(draft).action == DraftAction::Done);
            REQUIRE(picks[0].size() == static_cast<std::size_t>(teamSize));
            REQUIRE(picks[1].size() == static_cast<std::size_t>(teamSize));

            const auto check = [&](std::uint8_t human, Ids teamA) {
                const int humanCharacter = human;
                CAPTURE(humanCharacter);
                Ids expected = std::move(teamA);
                expected.resize(std::size_t{kMaxTeamSize}, kNone);
                expected.insert(expected.end(), picks[1].begin(), picks[1].end());
                expected.resize(std::size_t{kMaxPlayers}, kNone);
                CHECK(textOf(draftCharacters(draft, human)) == textOf(expected));
            };
            for (const std::uint8_t human : picks[0]) {
                Ids teamA = picks[0];
                std::erase(teamA, human);
                teamA.insert(teamA.begin(), human);
                check(human, teamA);
            }
            check(kNone, picks[0]);
            // plan.md, Interface: a character that is not a pick of team A acts like kNone.
            check(picks[1].back(), picks[0]);
            check(banned.front(), picks[0]);
            check(static_cast<std::uint8_t>(kRosterSize), picks[0]);
        }
    }
}
