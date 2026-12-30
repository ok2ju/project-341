#include "drafts.h"

#include <climits>
#include <string>

using namespace p341;
using namespace drafts;

namespace {

// More rows than the longest draft has turns.
constexpr int kLargeRoster = kMaxDraftTurns + 1;

// Plays the draft with the characters 0, 1, 2 and so on. Gives the name of each turn, up to "done".
std::string orderOf(DraftState draft) {
    const Roster roster = equalRoster(kLargeRoster);
    std::string order;
    for (int turn = 0; turn <= kMaxDraftTurns; ++turn) {
        const DraftTurn current = draftTurn(draft);
        order += nameOf(current);
        if (current.action == DraftAction::Done) {
            return order;
        }
        order += ", ";
        const std::optional<DraftState> next =
            draftApply(draft, roster, static_cast<std::uint8_t>(turn));
        if (!next.has_value()) {
            return order + "refused";
        }
        draft = *next;
    }
    return order + "no end";
}

// `order` with the letters of the teams in place of F, the first team, and S, the second one.
std::string withFirst(std::string order, int first) {
    for (char &letter : order) {
        if (letter == 'F') {
            letter = first == 0 ? 'A' : 'B';
        } else if (letter == 'S') {
            letter = first == 0 ? 'B' : 'A';
        }
    }
    return order;
}

} // namespace

// Criterion A1 (PLAN 15 "Order": bans 1 1, picks 1 2 2 2 2 1), and the worries "the picks follow
// A B A B", "a small team size cuts the order at the wrong place" and "the order is right for one
// coin result only".
TEST_CASE("order: one ban each and then picks 1 2 2 2 2 1 cut at the team size (table: 5 team "
          "sizes and both coin results)") {
    struct Row {
        int teamSize;
        const char *order;
    };
    const Row rows[] = {
        {1, "ban F, ban S, pick F, pick S, done"},
        {2, "ban F, ban S, pick F, pick S, pick S, pick F, done"},
        {3, "ban F, ban S, pick F, pick S, pick S, pick F, pick F, pick S, done"},
        {4, "ban F, ban S, pick F, pick S, pick S, pick F, pick F, pick S, pick S, pick F, done"},
        {5, "ban F, ban S, pick F, pick S, pick S, pick F, pick F, pick S, pick S, pick F, pick F, "
            "pick S, done"},
    };
    for (int first = 0; first < kTeams; ++first) {
        CAPTURE(first);
        const std::uint64_t seed = seedWithFirst(first);
        for (const Row &row : rows) {
            CAPTURE(row.teamSize);
            CHECK(orderOf(draftStart(seed, row.teamSize, 1)) == withFirst(row.order, first));
        }
    }
}

// Criterion R2 (plan.md, Interface): no ban turn, several bans in turns, and the limits.
TEST_CASE("order: other numbers of bans and values outside the limits (table: 9 rows and both coin "
          "results)") {
    struct Row {
        int teamSize;
        int bansPerTeam;
        const char *order;
    };
    const char *const kOnePick = "pick F, pick S, done";
    const char *const kFiveBans = "ban F, ban S, ban F, ban S, ban F, ban S, ban F, ban S, ban F, "
                                  "ban S, pick F, pick S, done";
    const char *const kFivePicks = "pick F, pick S, pick S, pick F, pick F, pick S, pick S, pick "
                                   "F, pick F, pick S, done";
    const Row rows[] = {
        {1, 0, kOnePick},
        {2, 2, "ban F, ban S, ban F, ban S, pick F, pick S, pick S, pick F, done"},
        {1, kMaxBansPerTeam, kFiveBans},
        {1, -1, kOnePick},
        {1, INT_MIN, kOnePick},
        {1, kMaxBansPerTeam + 1, kFiveBans},
        {kMaxTeamSize + 1, 0, kFivePicks},
        {INT_MAX, 0, kFivePicks},
        {-1, 1, "ban F, ban S, done"},
    };
    for (int first = 0; first < kTeams; ++first) {
        CAPTURE(first);
        const std::uint64_t seed = seedWithFirst(first);
        for (const Row &row : rows) {
            CAPTURE(row.teamSize);
            CAPTURE(row.bansPerTeam);
            CHECK(orderOf(draftStart(seed, row.teamSize, row.bansPerTeam)) ==
                  withFirst(row.order, first));
        }
    }
}
