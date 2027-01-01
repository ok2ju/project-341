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
    CharacterRow{
        .codeName = "Kite",
        .signatureWeapon = 3,
        .movementSkill = 6,
        .controlSkill = 7,
        .protectSkill = 8,
    },
    CharacterRow{
        .codeName = "Wren",
        .signatureWeapon = 4,
        .movementSkill = 9,
        .controlSkill = 10,
        .protectSkill = 11,
    },
    CharacterRow{
        .codeName = "Flint",
        .signatureWeapon = 5,
        .movementSkill = 12,
        .controlSkill = 13,
        .protectSkill = 14,
    },
    CharacterRow{
        .codeName = "Moss",
        .signatureWeapon = 6,
        .movementSkill = 15,
        .controlSkill = 16,
        .protectSkill = 17,
    },
    CharacterRow{
        .codeName = "Pike",
        .signatureWeapon = 7,
        .movementSkill = 18,
        .controlSkill = 19,
        .protectSkill = 20,
    },
    CharacterRow{
        .codeName = "Dune",
        .signatureWeapon = 8,
        .movementSkill = 21,
        .controlSkill = 22,
        .protectSkill = 23,
    },
    CharacterRow{
        .codeName = "Rook",
        .signatureWeapon = 9,
        .movementSkill = 24,
        .controlSkill = 25,
        .protectSkill = 26,
    },
    CharacterRow{
        .codeName = "Vale",
        .signatureWeapon = 10,
        .movementSkill = 27,
        .controlSkill = 28,
        .protectSkill = 29,
    },
    CharacterRow{
        .codeName = "Ember",
        .signatureWeapon = 11,
        .movementSkill = 30,
        .controlSkill = 31,
        .protectSkill = 32,
    },
    CharacterRow{
        .codeName = "Quill",
        .signatureWeapon = 12,
        .movementSkill = 33,
        .controlSkill = 34,
        .protectSkill = 35,
    },
};

} // namespace

std::span<const CharacterRow> characterTable() { return kCharacters; }

} // namespace p341
