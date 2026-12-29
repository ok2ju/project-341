#include "sim/draft.h"

#include "core/pcg32.h"

#include <algorithm>
#include <cstddef>

namespace p341 {

namespace {

// The stream of the draft for the match seed. The world has 0, the bots have 1 to 10 and the teams
// have 11 and 12.
constexpr uint64_t kDraftStream = 13;

// A random row, with the chance of its share of all weights. Draws one number.
uint8_t weightedPick(std::span<const CharacterRow> roster, Pcg32 &rng) {
    float sum = 0.0f;
    for (const CharacterRow &row : roster) {
        sum += row.draftWeight;
    }
    float rest = pcg32Unit(rng) * sum;
    uint8_t pick = kNone;
    for (std::size_t id = 0; id < roster.size(); ++id) {
        if (roster[id].draftWeight <= 0.0f) {
            continue;
        }
        // The last row with a weight stays the pick when rounding leaves a rest after it.
        pick = static_cast<uint8_t>(id);
        rest -= roster[id].draftWeight;
        if (rest < 0.0f) {
            break;
        }
    }
    return pick;
}

} // namespace

DraftState autoDraft(uint64_t seed, int teamSize, int /*bansPerTeam*/,
                     std::span<const CharacterRow> roster) {
    Pcg32 rng = pcg32Seed(seed, kDraftStream);
    DraftState draft{};
    // `World::load` refuses a wrong team size later. Here it must only not write past the array.
    const int pickCount = std::clamp(teamSize, 0, kMaxTeamSize);
    for (auto &picks : draft.picks) {
        picks.fill(kNone);
        for (uint8_t &pick : std::span(picks).first(static_cast<std::size_t>(pickCount))) {
            pick = weightedPick(roster, rng);
        }
    }
    return draft;
}

} // namespace p341
