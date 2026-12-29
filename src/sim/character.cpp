#include "sim/character.h"

#include <array>

namespace p341 {

namespace {

// The rows of PLAN 14. `signatureWeapon` is the index of a row in the weapon table, and each skill
// is the index of a row in the skill table.
constexpr std::array kCharacters{
    CharacterRow{
        .codeName = "Bolt",
        .signatureWeapon = 1,
        .movementSkill = 0,
        .controlSkill = 1,
        .protectSkill = 2,
    },
    CharacterRow{
        .codeName = "Mast",
        .signatureWeapon = 2,
        .movementSkill = 3,
        .controlSkill = 4,
        .protectSkill = 5,
    },
};

} // namespace

std::span<const CharacterRow> characterTable() { return kCharacters; }

} // namespace p341
