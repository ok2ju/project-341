#include "sim/character.h"

#include <array>

namespace p341 {

namespace {

// The silhouettes [tune]. +X is in front and +Y is on the left.

// Two high shoulder pads and a chest plate. The pads are deeper than the torso, because two faces
// in one plane flicker.
constexpr auto kBoltModel = std::to_array<ModelBox>({
    {.mins = {-6.4f, 10.0f, 11.0f}, .maxs = {6.4f, 13.5f, 21.0f}},
    {.mins = {-6.4f, -13.5f, 11.0f}, .maxs = {6.4f, -10.0f, 21.0f}},
    {.mins = {5.0f, -6.0f, 4.0f}, .maxs = {9.0f, 6.0f, 14.0f}},
});
static_assert(kBoltModel.size() <= kMaxModelBoxes);

// A thin pole as high as the head, and a pack that holds it on the back.
constexpr auto kMastModel = std::to_array<ModelBox>({
    {.mins = {-13.0f, -1.5f, 0.0f}, .maxs = {-10.0f, 1.5f, 32.0f}},
    {.mins = {-11.0f, -6.0f, 3.0f}, .maxs = {-5.0f, 6.0f, 15.0f}},
});
static_assert(kMastModel.size() <= kMaxModelBoxes);

// The rows of PLAN 14. `signatureWeapon` is the index of a row in the weapon table, and each skill
// is the index of a row in the skill table.
constexpr std::array kCharacters{
    CharacterRow{
        .codeName = "Bolt",
        .signatureWeapon = 1,
        .movementSkill = 0,
        .controlSkill = 1,
        .protectSkill = 2,
        .model = kBoltModel,
    },
    CharacterRow{
        .codeName = "Mast",
        .signatureWeapon = 2,
        .movementSkill = 3,
        .controlSkill = 4,
        .protectSkill = 5,
        .model = kMastModel,
    },
};

} // namespace

std::span<const CharacterRow> characterTable() { return kCharacters; }

} // namespace p341
