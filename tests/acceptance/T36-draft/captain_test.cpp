#include "drafts.h"

#include <algorithm>
#include <cmath>

using namespace p341;
using namespace drafts;

namespace {

double shareOf(int count, int total) {
    return total == 0 ? 0.0 : static_cast<double>(count) / static_cast<double>(total);
}

} // namespace

// Criterion A3 (PLAN 15 "Captains"), and the worries "the weights count banned rows so the shares
// are wrong late in the draft" and "the last row is picked too often". The seeds are fixed, so the
// shares are the same in every run. The standard deviation of a share is at most 0.5 points.
TEST_CASE("captain: each free character has the share of its weight (table: 4 drafts and 10000 "
          "seeds)") {
    struct Row {
        std::string name;
        Ids choices; // of the turns before
    };
    const std::vector<float> weights = {1.0f, 2.0f, 3.0f, 4.0f, 0.0f, 1.0f,
                                        1.0f, 2.0f, 2.0f, 1.0f, 1.0f, 2.0f};
    const Row rows[] = {
        {"the first ban", {}},
        {"the first pick after the bans of two heavy rows", {3, 2}},
        {"a pick after the bans of the last row and the row of weight 0", {11, 4, 3}},
        {"a late pick with 4 free rows", {3, 0, 1, 2, 5, 6, 7, 8}},
    };
    const Roster roster = rosterOf(weights);
    for (const Row &row : rows) {
        CAPTURE(row.name);
        std::vector<int> counts(roster.size(), 0);
        int outside = 0;
        for (int seed = 0; seed < kSeeds; ++seed) {
            const DraftState draft = after(
                draftStart(static_cast<std::uint64_t>(seed), kMaxTeamSize, 1), roster, row.choices);
            const std::uint8_t choice = draftBotChoice(draft, roster);
            if (choice < roster.size()) {
                ++counts[choice];
            } else {
                ++outside;
            }
        }
        REQUIRE(outside == 0);

        const auto isFree = [&row](std::size_t id) {
            return std::ranges::count(row.choices, static_cast<std::uint8_t>(id)) == 0;
        };
        double sum = 0.0;
        for (std::size_t id = 0; id < weights.size(); ++id) {
            sum += isFree(id) ? static_cast<double>(weights[id]) : 0.0;
        }
        for (std::size_t id = 0; id < weights.size(); ++id) {
            CAPTURE(id);
            const double share = shareOf(counts[id], kSeeds);
            CAPTURE(share);
            if (!isFree(id) || weights[id] == 0.0f) {
                CHECK(counts[id] == 0);
            } else {
                CHECK(std::abs(share - (static_cast<double>(weights[id]) / sum)) <= kTolerance);
            }
        }
    }
}

// Criterion R1, and the worries "team A always goes first", "every turn uses the same random
// number" and "the bot choice depends on the coin". The given choices take rows of weight 0 only,
// so each turn has the same three rows to choose from. Two turns with their own random numbers then
// agree in a third of the drafts.
TEST_CASE("captain: the coin is fair and each turn has its own random number (10000 seeds)") {
    constexpr int kWeighted = 3;
    constexpr int kTurns = 12;           // 1 ban and 5 picks per team
    constexpr double kThird = 1.0 / 3.0; // the share of each row with a weight
    constexpr double kHalfSeedsTolerance = 0.03;
    std::vector<float> weights(static_cast<std::size_t>(kWeighted), 1.0f);
    weights.resize(static_cast<std::size_t>(kWeighted + kTurns), 0.0f);
    const Roster roster = rosterOf(weights);

    std::array<int, kTeams> firsts{};
    // [team that goes first][turn][row]
    std::array<std::array<std::array<int, kWeighted>, kTurns>, kTeams> counts{};
    std::array<std::array<int, kTurns>, kTurns> same{}; // [i][j]: turn i and turn j agree
    int outside = 0;
    for (int seed = 0; seed < kSeeds; ++seed) {
        DraftState draft = draftStart(static_cast<std::uint64_t>(seed), kMaxTeamSize, 1);
        const auto first = static_cast<std::size_t>(draftTurn(draft).team);
        REQUIRE(first < firsts.size());
        ++firsts[first];
        std::array<std::uint8_t, kTurns> choices{};
        for (std::size_t turn = 0; turn < choices.size(); ++turn) {
            choices[turn] = draftBotChoice(draft, roster);
            if (choices[turn] < kWeighted) {
                ++counts[first][turn][choices[turn]];
            } else {
                ++outside;
            }
            for (std::size_t older = 0; older < turn; ++older) {
                same[older][turn] += choices[older] == choices[turn] ? 1 : 0;
            }
            draft = after(draft, roster, {static_cast<std::uint8_t>(kWeighted + turn)});
        }
    }
    REQUIRE(outside == 0);

    const double shareOfA = shareOf(firsts[0], kSeeds);
    CAPTURE(shareOfA);
    CHECK(std::abs(shareOfA - 0.5) <= kTolerance);
    for (std::size_t turn = 0; turn < std::size_t{kTurns}; ++turn) {
        CAPTURE(turn);
        for (std::size_t first = 0; first < firsts.size(); ++first) {
            CAPTURE(first);
            for (std::size_t id = 0; id < std::size_t{kWeighted}; ++id) {
                CAPTURE(id);
                const double share = shareOf(counts[first][turn][id], firsts[first]);
                CAPTURE(share);
                CHECK(std::abs(share - kThird) <= kHalfSeedsTolerance);
            }
        }
        for (std::size_t older = 0; older < turn; ++older) {
            CAPTURE(older);
            const double share = shareOf(same[older][turn], kSeeds);
            CAPTURE(share);
            CHECK(std::abs(share - kThird) <= kTolerance);
        }
    }
}

// plan.md, Interface: `draftBotChoice` gives kNone when nobody is left to choose.
TEST_CASE("captain: a finished draft and a draft with no free character give no character") {
    const Roster roster = equalRoster(3);
    const DraftState start = draftStart(1, 2, 1);
    REQUIRE(draftTurn(start).action == DraftAction::Ban);
    CHECK(int{draftBotChoice(start, roster)} < 3);
    CHECK(int{draftBotChoice(start, {})} == int{kNone});

    // The draft has 6 turns, and 3 characters are gone.
    const DraftState empty = after(start, roster, {2, 0, 1});
    REQUIRE(draftTurn(empty).action == DraftAction::Pick);
    CHECK(int{draftBotChoice(empty, roster)} == int{kNone});

    const DraftState finished = after(draftStart(1, 1, 0), roster, {2, 0});
    REQUIRE(draftTurn(finished).action == DraftAction::Done);
    CHECK(int{draftBotChoice(finished, roster)} == int{kNone});
}
