#include <doctest/doctest.h>

#include "sim/character.h"
#include "sim/draft.h"
#include "sim/limits.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

using namespace p341;

namespace {

constexpr int kBans = 1;
constexpr int kSeeds = 10000;       // plan.md, criterion A5
constexpr double kTolerance = 0.02; // ±2 percentage points

// One row per weight. Each roster of this file has fewer than 2 × teamSize + 2 × kBans rows, so T36
// keeps the small-roster rule for it.
std::vector<CharacterRow> rosterOf(const std::vector<float> &weights) {
    REQUIRE_FALSE(characterTable().empty());
    std::vector<CharacterRow> roster;
    for (const float weight : weights) {
        CharacterRow row = characterTable().front(); // a later ticket adds columns
        row.draftWeight = weight;
        roster.push_back(row);
    }
    return roster;
}

std::uint8_t pickOf(const DraftState &draft, int slot) {
    return draft.picks[static_cast<std::size_t>(teamOf(slot))]
                      [static_cast<std::size_t>(slot % kMaxTeamSize)];
}

} // namespace

// Criterion A5 (PLAN 15 "Auto-draft", decisions 139 and 152), and the worries "the last row of the
// roster is never picked or picked too often", "a weight is ignored" and "all slots of a draft are
// equal": two slots have the same character as often as two independent picks. The seeds are fixed,
// so the shares are the same in every run. The standard deviation of a share is at most 0.5 points.
TEST_CASE("auto-draft: each slot gets each character with the share of its weight (table: 6 "
          "rosters and 10000 seeds)") {
    const std::vector<std::vector<float>> rosters = {
        {1.0f, 3.0f},       {3.0f, 1.0f},       {0.0f, 1.0f, 3.0f},
        {1.0f, 0.0f, 3.0f}, {1.0f, 3.0f, 0.0f}, {1.0f, 1.0f, 1.0f},
    };
    for (const std::vector<float> &weights : rosters) {
        double sum = 0.0;
        std::string line;
        for (const float weight : weights) {
            sum += static_cast<double>(weight);
            line += std::to_string(static_cast<int>(weight)) + " ";
        }
        CAPTURE(line);
        const std::vector<CharacterRow> roster = rosterOf(weights);

        std::array<std::vector<int>, kMaxPlayers> counts;
        counts.fill(std::vector<int>(roster.size(), 0));
        // [i][j]: the drafts in which slot i and slot j have the same character.
        std::array<std::array<int, kMaxPlayers>, kMaxPlayers> same{};
        int outside = 0;
        for (int seed = 0; seed < kSeeds; ++seed) {
            const DraftState draft =
                autoDraft(static_cast<std::uint64_t>(seed), kMaxTeamSize, kBans, roster);
            for (int slot = 0; slot < kMaxPlayers; ++slot) {
                const std::uint8_t pick = pickOf(draft, slot);
                if (pick >= roster.size()) {
                    ++outside;
                    continue;
                }
                const auto index = static_cast<std::size_t>(slot);
                ++counts[index][pick];
                for (int other = slot + 1; other < kMaxPlayers; ++other) {
                    same[index][static_cast<std::size_t>(other)] +=
                        pick == pickOf(draft, other) ? 1 : 0;
                }
            }
        }
        REQUIRE(outside == 0);

        double samePair = 0.0; // the chance that two independent picks are equal
        for (const float weight : weights) {
            const double share = static_cast<double>(weight) / sum;
            samePair += share * share;
        }
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            CAPTURE(slot);
            const auto index = static_cast<std::size_t>(slot);
            for (std::size_t id = 0; id < roster.size(); ++id) {
                CAPTURE(id);
                const double share = static_cast<double>(counts[index][id]) / kSeeds;
                CAPTURE(share);
                if (weights[id] == 0.0f) {
                    CHECK(counts[index][id] == 0);
                } else {
                    CHECK(std::abs(share - (static_cast<double>(weights[id]) / sum)) <= kTolerance);
                }
            }
            for (int other = slot + 1; other < kMaxPlayers; ++other) {
                CAPTURE(other);
                const double share =
                    static_cast<double>(same[index][static_cast<std::size_t>(other)]) / kSeeds;
                CAPTURE(share);
                CHECK(std::abs(share - samePair) <= kTolerance);
            }
        }
    }
}

// Criterion A5, and the worries "equal seeds are compared with the same object" and "every seed
// gives the same draft". The second pass runs in the other order, so a generator that lives longer
// than one call shows.
TEST_CASE("auto-draft: equal seeds give equal drafts and different seeds do not") {
    const std::vector<CharacterRow> roster = rosterOf({1.0f, 3.0f});
    const std::vector<CharacterRow> copy = rosterOf({1.0f, 3.0f});
    constexpr int kSome = 100;
    std::vector<DraftState> drafts;
    std::set<std::array<std::array<std::uint8_t, kMaxTeamSize>, kTeamCount>> different;
    for (int seed = 0; seed < kSome; ++seed) {
        drafts.push_back(autoDraft(static_cast<std::uint64_t>(seed), kMaxTeamSize, kBans, roster));
        different.insert(drafts.back().picks);
    }
    int unequal = 0;
    for (int seed = kSome - 1; seed >= 0; --seed) {
        const DraftState again =
            autoDraft(static_cast<std::uint64_t>(seed), kMaxTeamSize, kBans, copy);
        const DraftState &first = drafts[static_cast<std::size_t>(seed)];
        unequal += again == first && again.picks == first.picks ? 0 : 1;
    }
    CHECK(unequal == 0);
    CHECK(different.size() > 1U);
}

// Criterion A5, the number of picks (plan.md, Interface). An empty roster gives no character.
TEST_CASE("auto-draft: teamSize fills that many picks of each team and no more (table: 1 to 5)") {
    const std::vector<CharacterRow> roster = rosterOf({1.0f, 3.0f});
    for (int teamSize = 1; teamSize <= kMaxTeamSize; ++teamSize) {
        CAPTURE(teamSize);
        REQUIRE(roster.size() < static_cast<std::size_t>((2 * teamSize) + (2 * kBans)));
        int wrong = 0;
        int wrongEmpty = 0;
        for (std::uint64_t seed = 0; seed < 100; ++seed) {
            const DraftState draft = autoDraft(seed, teamSize, kBans, roster);
            const DraftState empty = autoDraft(seed, teamSize, kBans, {});
            for (int slot = 0; slot < kMaxPlayers; ++slot) {
                const std::uint8_t pick = pickOf(draft, slot);
                const bool isFilled = slot % kMaxTeamSize < teamSize;
                wrong += (isFilled ? pick < roster.size() : pick == kNone) ? 0 : 1;
                wrongEmpty += pickOf(empty, slot) == kNone ? 0 : 1;
            }
        }
        CHECK(wrong == 0);
        CHECK(wrongEmpty == 0);
    }
}
