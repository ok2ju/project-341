#pragma once

#include "sim/character.h"
#include "sim/limits.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace p341 {

// The draft (PLAN 15, ADR 6.10): pure functions that read no world. "First" and "second" are turns
// of the draft, and the coin decides which team is first. A roster has at most kNone rows.

inline constexpr int kMaxBansPerTeam = 5;
inline constexpr int kMaxDraftTurns = kTeamCount * (kMaxBansPerTeam + kMaxTeamSize);

enum class DraftAction : uint8_t { Ban, Pick, Done };

struct DraftTurn {
    uint8_t team = 0; // 0 = A, 1 = B. 0 when the action is Done
    DraftAction action = DraftAction::Done;

    bool operator==(const DraftTurn &) const = default;
};

struct DraftState {
    uint64_t seed = 0;
    std::array<DraftTurn, kMaxDraftTurns> turns; // one turn is one character
    int turnCount = 0;
    int turnsDone = 0;
    // The character IDs of each team in the order of its turns, then kNone.
    std::array<std::array<uint8_t, kMaxBansPerTeam>, kTeamCount> bans{};
    std::array<std::array<uint8_t, kMaxTeamSize>, kTeamCount> picks{};

    bool operator==(const DraftState &) const = default;
};

// Flips the coin and lists the turns. The bans alternate: first, second. The picks go first 1,
// second 2, first 2, second 2, first 2, second 1, cut when each team has `teamSize`. A number
// outside its limits counts as the nearest limit.
DraftState draftStart(uint64_t seed, int teamSize, int bansPerTeam);

// The turn that waits for a character, or Done.
DraftTurn draftTurn(const DraftState &draft);

// The bot captain: a random free character for the current turn, weighted by `draftWeight`. When
// every free character has the weight 0, each one has the same chance. kNone when the draft is
// done or no character is free. Each turn has its own random number, so no earlier choice moves it.
uint8_t draftBotChoice(const DraftState &draft, std::span<const CharacterRow> roster);

// The draft after `character` is banned or picked in the current turn. Empty when the character is
// banned, taken or not in the roster, and when the draft is done.
std::optional<DraftState> draftApply(const DraftState &draft, std::span<const CharacterRow> roster,
                                     uint8_t character);

// The whole draft with the bot captain for both teams. A roster with fewer characters than the
// draft has turns gives no turns and no bans, and each pick is a random row, weighted by
// `draftWeight`, so a character can be there twice. A row of weight 0 is then never picked, and a
// roster without a weight gives kNone.
DraftState autoDraft(uint64_t seed, int teamSize, int bansPerTeam,
                     std::span<const CharacterRow> roster);

// The character of each slot from a finished draft, for `MatchConfig::characters`: the picks of
// each team in pick order, with `humanCharacter` moved to slot 0. A value that is not a pick of
// team A, such as kNone, moves nothing. An inactive slot has kNone.
std::array<uint8_t, kMaxPlayers> draftCharacters(const DraftState &draft, uint8_t humanCharacter);

} // namespace p341
