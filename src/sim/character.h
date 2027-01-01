#pragma once

#include "sim/limits.h"

#include <cstdint>
#include <span>
#include <string_view>

namespace p341 {

// One character (PLAN 14, ADR 6.9). A ticket adds the columns that it reads.
struct CharacterRow {
    std::string_view codeName;
    uint8_t signatureWeapon = kNone; // the weapon ID of weapon slot 2
    uint8_t movementSkill = kNone;   // the skill IDs, one per category
    uint8_t controlSkill = kNone;
    uint8_t protectSkill = kNone;
    float draftWeight = 1.0f; // the share of the row in a random pick of the draft
};

// The roster. The ID of a character is its index here.
std::span<const CharacterRow> characterTable();

} // namespace p341
