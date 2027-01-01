#pragma once

#include "render/model_file.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace p341 {

// The models of the weapons and their place in the view and in the hand of a player, and the looks
// of the characters (PLAN 10). Nothing here needs a window. All axes of a model are Z-up.

// The look of one weapon. Data only.
struct WeaponLook {
    std::string_view modelFile; // in assets/models/
    float viewScale = 1.0f;     // [tune], view units for one unit of the model
};

// One row for each row of weaponTable(), by weapon ID.
std::span<const WeaponLook> weaponLooks();

// Where the muzzle of every weapon is in the view: +X right, +Y up, -Z forward. The tracers start
// there (render/effects.cpp).
inline constexpr glm::vec3 kMuzzlePoint{3.8f, -3.2f, -20.0f};

// From the model to the view space. `muzzle` is the place of the node `muzzle` in the model.
glm::mat4 weaponViewTransform(const WeaponLook &look, glm::vec3 muzzle);

struct WeaponModels {
    bool ok = false;
    std::string message;       // empty when ok
    std::vector<Model> models; // by weapon ID. Empty when not ok
};

// Reads the model of each look row from the folder `dir` (UTF-8). A file that does not load, or has
// no node `muzzle` or `grip`, is an error. The message names its path.
WeaponModels loadWeaponModels(std::string_view dir);

// From the model of a weapon to the model of the player. The node `grip` lies on the bone of the
// hand, and the weapon turns with the hand. `hand` goes from that bone to the model. `heldHand` is
// the same in the hold pose, where the barrel points along +X. Both have the same scale.
glm::mat4 weaponInHand(const glm::mat4 &hand, const glm::mat4 &heldHand, glm::vec3 grip);

inline constexpr int kMaxAttachments = 4; // of one character (PLAN 10)

// A model that is fixed to one bone of the body. Data only. The place is in the axes of the body in
// its bind pose, the T-pose: +X in front, +Y to the left, +Z up, the player origin at (0, 0, 0).
struct Attachment {
    std::string_view modelFile; // in assets/models/. Empty: this entry is not used
    std::string_view bone;
    glm::vec3 place{0.0f}; // [tune], of the centre of the bounds of the model
    glm::vec3 turn{0.0f};  // [tune], degrees around X, then Y, then Z, about that centre
    float scale = 1.0f;    // [tune]
    bool operator==(const Attachment &) const = default;
};

// The look of one character. Data only.
struct CharacterLook {
    std::string_view bodyFile;                             // in assets/models/, one of bodyFiles()
    glm::vec3 accent{1.0f};                                // [tune], sRGB
    std::array<Attachment, kMaxAttachments> attachments{}; // the used ones come first
    bool operator==(const CharacterLook &) const = default;
};

// One row for each row of characterTable(), by character ID.
std::span<const CharacterLook> characterLooks();

// The row of `character`. kNone, or an ID with no row: the first body and no attachment.
const CharacterLook &characterLook(uint8_t character);

// The used attachments of `look`, which must outlive the result.
std::span<const Attachment> attachmentsOf(const CharacterLook &look);

// From the model of the attachment to the body in the bind pose.
glm::mat4 attachmentTransform(const Attachment &attachment, const Model &model);

struct PlacedAttachment {
    int model = 0;             // an index into CharacterModels::models
    int bone = 0;              // an index into the bones of the body
    glm::mat4 transform{1.0f}; // attachmentTransform
};

struct CharacterModels {
    bool ok = false;
    std::string message;       // empty when ok
    std::vector<Model> models; // each attachment file once. Empty when not ok
    std::vector<std::vector<PlacedAttachment>> attachments; // by character ID. Empty when not ok
};

// Reads the attachments of each look row from the folder `dir` (UTF-8). A file that does not load
// is an error, and its message names the path. A bone that `body` does not have is an error, and
// its message names the bone and the path.
CharacterModels loadCharacterModels(std::string_view dir, const Model &body);

} // namespace p341
