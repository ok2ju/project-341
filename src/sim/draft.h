#pragma once

#include "sim/character.h"
#include "sim/limits.h"

#include <array>
#include <cstdint>
#include <span>

namespace p341 {

// The draft (PLAN 15, ADR 6.10): pure functions that read no world.

struct DraftState {
    // The character IDs of each team in pick order. kNone after the first `teamSize`.
    std::array<std::array<uint8_t, kMaxTeamSize>, kTeamCount> picks;

    bool operator==(const DraftState &) const = default;
};

// The small-roster rule of PLAN 15 for every roster until T36 adds the turns: no bans, and each
// pick is a random row of `roster`, weighted by `draftWeight`. A row of weight 0 is never picked.
// Equal arguments give equal picks. An empty roster gives kNone.
DraftState autoDraft(uint64_t seed, int teamSize, int bansPerTeam,
                     std::span<const CharacterRow> roster);

} // namespace p341
