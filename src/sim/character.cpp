#include "sim/character.h"

#include <array>

namespace p341 {

namespace {

// The rows of PLAN 14. `signatureWeapon` is the index of a row in the weapon table.
constexpr std::array kCharacters{
    CharacterRow{.codeName = "Bolt", .signatureWeapon = 1},
    CharacterRow{.codeName = "Mast", .signatureWeapon = 2},
};

} // namespace

std::span<const CharacterRow> characterTable() { return kCharacters; }

} // namespace p341
