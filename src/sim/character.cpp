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

// A thin spike on each shoulder and a narrow chest plate.
constexpr auto kPikeModel = std::to_array<ModelBox>({
    {.mins = {-1.5f, 10.0f, 10.0f}, .maxs = {1.5f, 13.0f, 32.0f}},
    {.mins = {-1.5f, -13.0f, 10.0f}, .maxs = {1.5f, -10.0f, 32.0f}},
    {.mins = {5.0f, -4.0f, 2.0f}, .maxs = {8.5f, 4.0f, 15.0f}},
});
static_assert(kPikeModel.size() <= kMaxModelBoxes);

// A pouch on each hip and a low roll on the back.
constexpr auto kDuneModel = std::to_array<ModelBox>({
    {.mins = {-4.0f, 11.5f, -2.0f}, .maxs = {4.0f, 14.2f, 7.0f}},
    {.mins = {-4.0f, -14.2f, -2.0f}, .maxs = {4.0f, -11.5f, 7.0f}},
    {.mins = {-11.0f, -9.0f, 0.0f}, .maxs = {-5.5f, 9.0f, 6.5f}},
});
static_assert(kDuneModel.size() <= kMaxModelBoxes);

// Four blocks around the head, like the top of a tower.
constexpr auto kRookModel = std::to_array<ModelBox>({
    {.mins = {2.0f, 10.0f, 9.0f}, .maxs = {6.4f, 13.5f, 26.0f}},
    {.mins = {-6.4f, 10.0f, 9.0f}, .maxs = {-2.0f, 13.5f, 26.0f}},
    {.mins = {2.0f, -13.5f, 9.0f}, .maxs = {6.4f, -10.0f, 26.0f}},
    {.mins = {-6.4f, -13.5f, 9.0f}, .maxs = {-2.0f, -10.0f, 26.0f}},
});
static_assert(kRookModel.size() <= kMaxModelBoxes);

// A thick belt and a tall quiver on the right of the back.
constexpr auto kValeModel = std::to_array<ModelBox>({
    {.mins = {5.5f, -10.0f, -1.5f}, .maxs = {10.0f, 10.0f, 3.5f}},
    {.mins = {-10.0f, -10.0f, -1.5f}, .maxs = {-5.5f, 10.0f, 3.5f}},
    {.mins = {-13.5f, -6.0f, 5.0f}, .maxs = {-10.2f, -2.0f, 30.0f}},
});
static_assert(kValeModel.size() <= kMaxModelBoxes);

// A big chest box and one tank on the back.
constexpr auto kEmberModel = std::to_array<ModelBox>({
    {.mins = {5.0f, -6.0f, 3.0f}, .maxs = {11.0f, 6.0f, 16.0f}},
    {.mins = {-11.5f, -4.0f, -1.0f}, .maxs = {-5.0f, 4.0f, 17.0f}},
    {.mins = {5.0f, -3.0f, -1.5f}, .maxs = {8.0f, 3.0f, 3.0f}},
});
static_assert(kEmberModel.size() <= kMaxModelBoxes);

// Three thin plates behind the head, on a mount.
constexpr auto kQuillModel = std::to_array<ModelBox>({
    {.mins = {-13.0f, 4.0f, 6.0f}, .maxs = {-10.0f, 7.0f, 32.0f}},
    {.mins = {-13.0f, -7.0f, 6.0f}, .maxs = {-10.0f, -4.0f, 32.0f}},
    {.mins = {-12.5f, -1.5f, 3.0f}, .maxs = {-10.0f, 1.5f, 24.0f}},
    {.mins = {-10.5f, -6.0f, 7.0f}, .maxs = {-5.5f, 6.0f, 11.0f}},
});
static_assert(kQuillModel.size() <= kMaxModelBoxes);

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
    CharacterRow{
        .codeName = "Pike",
        .signatureWeapon = 7,
        .movementSkill = 18,
        .controlSkill = 19,
        .protectSkill = 20,
        .model = kPikeModel,
    },
    CharacterRow{
        .codeName = "Dune",
        .signatureWeapon = 8,
        .movementSkill = 21,
        .controlSkill = 22,
        .protectSkill = 23,
        .model = kDuneModel,
    },
    CharacterRow{
        .codeName = "Rook",
        .signatureWeapon = 9,
        .movementSkill = 24,
        .controlSkill = 25,
        .protectSkill = 26,
        .model = kRookModel,
    },
    CharacterRow{
        .codeName = "Vale",
        .signatureWeapon = 10,
        .movementSkill = 27,
        .controlSkill = 28,
        .protectSkill = 29,
        .model = kValeModel,
    },
    CharacterRow{
        .codeName = "Ember",
        .signatureWeapon = 11,
        .movementSkill = 30,
        .controlSkill = 31,
        .protectSkill = 32,
        .model = kEmberModel,
    },
    CharacterRow{
        .codeName = "Quill",
        .signatureWeapon = 12,
        .movementSkill = 33,
        .controlSkill = 34,
        .protectSkill = 35,
        .model = kQuillModel,
    },
};

} // namespace

std::span<const CharacterRow> characterTable() { return kCharacters; }

} // namespace p341
