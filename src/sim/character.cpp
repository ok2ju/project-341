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

// A tall plate behind the head, on a mount.
constexpr auto kKiteModel = std::to_array<ModelBox>({
    {.mins = {-13.0f, -7.0f, 6.0f}, .maxs = {-10.0f, 7.0f, 28.0f}},
    {.mins = {-10.5f, -3.0f, 8.0f}, .maxs = {-5.5f, 3.0f, 14.0f}},
});
static_assert(kKiteModel.size() <= kMaxModelBoxes);

// Two tubes on the back and a belt.
constexpr auto kWrenModel = std::to_array<ModelBox>({
    {.mins = {-12.0f, 3.0f, 0.0f}, .maxs = {-5.5f, 7.5f, 16.0f}},
    {.mins = {-12.0f, -7.5f, 0.0f}, .maxs = {-5.5f, -3.0f, 16.0f}},
    {.mins = {5.0f, -8.0f, -1.0f}, .maxs = {8.5f, 8.0f, 3.0f}},
});
static_assert(kWrenModel.size() <= kMaxModelBoxes);

// One high shoulder pad on the left, a chest bag and a pack on the right.
constexpr auto kFlintModel = std::to_array<ModelBox>({
    {.mins = {-6.4f, 10.0f, 8.0f}, .maxs = {6.4f, 13.5f, 25.0f}},
    {.mins = {5.0f, -7.0f, 1.0f}, .maxs = {9.0f, 7.0f, 8.0f}},
    {.mins = {-10.0f, -9.0f, 1.0f}, .maxs = {-5.0f, 0.0f, 12.0f}},
});
static_assert(kFlintModel.size() <= kMaxModelBoxes);

// A wide hump and two front bags.
constexpr auto kMossModel = std::to_array<ModelBox>({
    {.mins = {-12.0f, -8.0f, 1.0f}, .maxs = {-5.0f, 8.0f, 17.0f}},
    {.mins = {5.0f, 2.0f, -1.5f}, .maxs = {9.5f, 9.0f, 6.0f}},
    {.mins = {5.0f, -9.0f, -1.5f}, .maxs = {9.5f, -2.0f, 6.0f}},
});
static_assert(kMossModel.size() <= kMaxModelBoxes);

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
    CharacterRow{
        .codeName = "Kite",
        .signatureWeapon = 3,
        .movementSkill = 6,
        .controlSkill = 7,
        .protectSkill = 8,
        .model = kKiteModel,
    },
    CharacterRow{
        .codeName = "Wren",
        .signatureWeapon = 4,
        .movementSkill = 9,
        .controlSkill = 10,
        .protectSkill = 11,
        .model = kWrenModel,
    },
    CharacterRow{
        .codeName = "Flint",
        .signatureWeapon = 5,
        .movementSkill = 12,
        .controlSkill = 13,
        .protectSkill = 14,
        .model = kFlintModel,
    },
    CharacterRow{
        .codeName = "Moss",
        .signatureWeapon = 6,
        .movementSkill = 15,
        .controlSkill = 16,
        .protectSkill = 17,
        .model = kMossModel,
    },
};

} // namespace

std::span<const CharacterRow> characterTable() { return kCharacters; }

} // namespace p341
