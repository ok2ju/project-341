#pragma once

// Helpers for the tests of T36: rosters with given weights, a seed for each result of the coin, a
// draft after given choices, and the turns and lists of a draft as text.
//
// "Rules for the tests" of plan.md: a roster is made of copies of a table row, no test lists the
// fields of `DraftState` by position, and no test asserts the exact choice of a seed.

#include <doctest/doctest.h>

#include "sim/character.h"
#include "sim/draft.h"
#include "sim/limits.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace drafts {

using Ids = std::vector<std::uint8_t>;
using Roster = std::vector<p341::CharacterRow>;

inline constexpr int kSeeds = 10000;       // plan.md, criteria A3 and R1
inline constexpr double kTolerance = 0.02; // ±2 percentage points
inline constexpr int kTeams = p341::kTeamCount;

// One row per weight.
inline Roster rosterOf(const std::vector<float> &weights) {
    REQUIRE_FALSE(p341::characterTable().empty());
    Roster roster;
    for (const float weight : weights) {
        p341::CharacterRow row = p341::characterTable().front(); // a later ticket adds columns
        row.draftWeight = weight;
        roster.push_back(row);
    }
    return roster;
}

inline Roster equalRoster(int size) {
    return rosterOf(std::vector<float>(static_cast<std::size_t>(size), 1.0f));
}

// The smallest seed whose coin lets `team` go first.
inline std::uint64_t seedWithFirst(int team) {
    for (std::uint64_t seed = 0; seed < 100; ++seed) {
        const p341::DraftTurn turn = p341::draftTurn(p341::draftStart(seed, 1, 1));
        if (turn.action == p341::DraftAction::Ban && int{turn.team} == team) {
            return seed;
        }
    }
    CAPTURE(team);
    FAIL("the team never goes first");
    return 0;
}

// `draft` after each of `choices`, one per turn.
inline p341::DraftState after(p341::DraftState draft, std::span<const p341::CharacterRow> roster,
                              const Ids &choices) {
    for (const std::uint8_t character : choices) {
        const int id = character;
        CAPTURE(id);
        const std::optional<p341::DraftState> next = p341::draftApply(draft, roster, character);
        REQUIRE(next.has_value());
        draft = *next;
    }
    return draft;
}

// "3 7 0". kNone is "-".
inline std::string textOf(std::span<const std::uint8_t> ids) {
    std::string text;
    for (const std::uint8_t id : ids) {
        text += text.empty() ? "" : " ";
        text += id == p341::kNone ? "-" : std::to_string(int{id});
    }
    return text;
}

inline std::string nameOf(const p341::DraftTurn &turn) {
    if (turn.action == p341::DraftAction::Done) {
        return "done";
    }
    const std::string action = turn.action == p341::DraftAction::Ban ? "ban " : "pick ";
    return action + (turn.team == 0 ? "A" : "B");
}

// Every ban and pick of `draft` that is not kNone: the bans of A and B, then the picks of A and B.
inline Ids usedIn(const p341::DraftState &draft) {
    Ids used;
    for (const auto &bans : draft.bans) {
        for (const std::uint8_t id : bans) {
            if (id != p341::kNone) {
                used.push_back(id);
            }
        }
    }
    for (const auto &picks : draft.picks) {
        for (const std::uint8_t id : picks) {
            if (id != p341::kNone) {
                used.push_back(id);
            }
        }
    }
    return used;
}

// The entries of `list` before the first kNone. -1 when a character comes after a kNone.
inline int filledOf(std::span<const std::uint8_t> list) {
    int count = 0;
    bool hasEnded = false;
    for (const std::uint8_t id : list) {
        if (id == p341::kNone) {
            hasEnded = true;
        } else if (hasEnded) {
            return -1;
        } else {
            ++count;
        }
    }
    return count;
}

} // namespace drafts
