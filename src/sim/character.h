#pragma once

#include "sim/limits.h"
#include "sim/model_box.h"

#include <cstdint>
#include <span>
#include <string_view>

namespace p341 {

inline constexpr int kMaxModelBoxes = 4;

// One character (PLAN 14, ADR 6.9). A ticket adds the columns that it reads.
struct CharacterRow {
    std::string_view codeName;
    uint8_t signatureWeapon = kNone; // the weapon ID of weapon slot 2
    uint8_t movementSkill = kNone;   // the skill IDs, one per category
    uint8_t controlSkill = kNone;
    uint8_t protectSkill = kNone;
    float draftWeight = 1.0f; // the share of the row in a random pick of the draft
    // 1 to kMaxModelBoxes boxes that make the silhouette, relative to the origin of a standing
    // player with yaw 0. The head, the torso and the legs are the same for all characters, as the
    // hit volumes are. No box leaves the body box or enters the head box at any yaw, so that a
    // silhouette gives no advantage.
    std::span<const ModelBox> model;
};

// The roster. The ID of a character is its index here.
std::span<const CharacterRow> characterTable();

} // namespace p341
