#include "sim/draft.h"

#include "core/pcg32.h"

#include <algorithm>
#include <cstddef>

namespace p341 {

namespace {

// The stream of the draft for the match seed. The world has 0, the bots have 1 to 10 and the teams
// have 11 and 12.
constexpr uint64_t kDraftStream = 13;

// The weight of each character ID in a random pick. 0 for an ID that cannot be picked.
using Weights = std::array<float, kNone>;

// A random ID, with the chance of its share of all weights. kNone when every weight is 0. Draws one
// number.
uint8_t weightedPick(const Weights &weights, Pcg32 &rng) {
    float sum = 0.0f;
    for (const float weight : weights) {
        sum += weight;
    }
    float rest = pcg32Unit(rng) * sum;
    uint8_t pick = kNone;
    for (std::size_t id = 0; id < weights.size(); ++id) {
        if (weights[id] <= 0.0f) {
            continue;
        }
        // The last row with a weight stays the pick when rounding leaves a rest after it.
        pick = static_cast<uint8_t>(id);
        rest -= weights[id];
        if (rest < 0.0f) {
            break;
        }
    }
    return pick;
}

// True when no team has banned or picked the character.
bool isFree(const DraftState &draft, uint8_t character) {
    const auto hasCharacter = [character](const auto &list) {
        return std::ranges::find(list, character) != list.end();
    };
    return std::ranges::none_of(draft.bans, hasCharacter) &&
           std::ranges::none_of(draft.picks, hasCharacter);
}

} // namespace

DraftState draftStart(uint64_t seed, int teamSize, int bansPerTeam) {
    DraftState draft{};
    draft.seed = seed;
    for (auto &bans : draft.bans) {
        bans.fill(kNone);
    }
    for (auto &picks : draft.picks) {
        picks.fill(kNone);
    }

    Pcg32 rng = pcg32Seed(seed, kDraftStream);
    const int first = pcg32Unit(rng) < 0.5f ? 0 : 1;
    // `World::load` refuses a wrong team size later. Here it must only not write past the array.
    const int banCount = kTeamCount * std::clamp(bansPerTeam, 0, kMaxBansPerTeam);
    const int pickCount = kTeamCount * std::clamp(teamSize, 0, kMaxTeamSize);
    const auto addTurn = [&](bool isSecond, DraftAction action) {
        const int team = isSecond ? 1 - first : first;
        draft.turns[static_cast<std::size_t>(draft.turnCount)] = {
            .team = static_cast<uint8_t>(team),
            .action = action,
        };
        ++draft.turnCount;
    };
    for (int ban = 0; ban < banCount; ++ban) {
        addTurn(ban % 2 == 1, DraftAction::Ban);
    }
    for (int pick = 0; pick < pickCount; ++pick) {
        // After the single first pick, the teams change after every two picks.
        addTurn((pick + 1) / 2 % 2 == 1, DraftAction::Pick);
    }
    return draft;
}

DraftTurn draftTurn(const DraftState &draft) {
    if (draft.turnsDone >= draft.turnCount) {
        return {};
    }
    return draft.turns[static_cast<std::size_t>(draft.turnsDone)];
}

uint8_t draftBotChoice(const DraftState &draft, std::span<const CharacterRow> roster) {
    if (draftTurn(draft).action == DraftAction::Done) {
        return kNone;
    }
    Weights weights{};
    Weights equalWeights{};
    bool hasWeight = false;
    for (std::size_t id = 0; id < std::min(roster.size(), weights.size()); ++id) {
        if (isFree(draft, static_cast<uint8_t>(id))) {
            weights[id] = roster[id].draftWeight;
            equalWeights[id] = 1.0f;
            hasWeight = hasWeight || weights[id] > 0.0f;
        }
    }
    // Draw 0 of the generator is the coin, and draw k + 1 belongs to turn k.
    Pcg32 rng = pcg32Seed(draft.seed, kDraftStream);
    for (int draw = 0; draw <= draft.turnsDone; ++draw) {
        pcg32Next(rng);
    }
    return weightedPick(hasWeight ? weights : equalWeights, rng);
}

std::optional<DraftState> draftApply(const DraftState &draft, std::span<const CharacterRow> roster,
                                     uint8_t character) {
    const DraftTurn turn = draftTurn(draft);
    if (turn.action == DraftAction::Done || character >= roster.size() ||
        !isFree(draft, character)) {
        return std::nullopt;
    }
    DraftState next = draft;
    const std::span<uint8_t> list = turn.action == DraftAction::Ban
                                        ? std::span<uint8_t>(next.bans[turn.team])
                                        : std::span<uint8_t>(next.picks[turn.team]);
    // The list has a kNone, because `draftStart` gives a team no more turns than entries.
    *std::ranges::find(list, kNone) = character;
    ++next.turnsDone;
    return next;
}

DraftState autoDraft(uint64_t seed, int teamSize, int bansPerTeam,
                     std::span<const CharacterRow> roster) {
    DraftState draft = draftStart(seed, teamSize, bansPerTeam);
    if (roster.size() >= static_cast<std::size_t>(draft.turnCount)) {
        // The roster has a free character for every turn, so only a finished draft gives no next
        // one.
        for (std::optional<DraftState> next = draft; next.has_value();
             next = draftApply(draft, roster, draftBotChoice(draft, roster))) {
            draft = *next;
        }
        return draft;
    }

    draft.turns.fill({});
    draft.turnCount = 0;
    Weights weights{};
    for (std::size_t id = 0; id < std::min(roster.size(), weights.size()); ++id) {
        weights[id] = roster[id].draftWeight;
    }
    Pcg32 rng = pcg32Seed(seed, kDraftStream);
    const auto pickCount = static_cast<std::size_t>(std::clamp(teamSize, 0, kMaxTeamSize));
    for (auto &picks : draft.picks) {
        for (uint8_t &pick : std::span(picks).first(pickCount)) {
            pick = weightedPick(weights, rng);
        }
    }
    return draft;
}

std::array<uint8_t, kMaxPlayers> draftCharacters(const DraftState &draft, uint8_t humanCharacter) {
    auto teamA = draft.picks[0];
    // An inactive slot has kNone too, and it must stay behind the picks.
    std::ranges::stable_partition(teamA, [humanCharacter](uint8_t character) {
        return character == humanCharacter && character != kNone;
    });
    std::array<uint8_t, kMaxPlayers> characters{};
    std::ranges::copy(teamA, characters.begin());
    std::ranges::copy(draft.picks[1], characters.begin() + kMaxTeamSize);
    return characters;
}

} // namespace p341
