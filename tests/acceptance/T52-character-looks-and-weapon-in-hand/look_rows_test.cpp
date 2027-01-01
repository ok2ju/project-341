#include "attachments.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;

namespace {

// --- The looks that the owner accepted -----------------------------------------------------------

// Table 3 of T46 (decision 687), an owner answer. Two values are those of plan.md: the disc of Mast
// is on the shoulder and not on the arm (night choice 4), and the sides that the table does not
// name.
enum class Axis : std::uint8_t { Any, Across, Up };
struct Part {
    std::string_view name; // the file is attach_<name>.glb
    std::string_view bone;
    std::string_view side;
    Axis longest = Axis::Any; // where the silhouette of the table names a pole, a spike or a roll
};
struct OwnerLook {
    std::string_view character;
    glm::vec3 accent; // sRGB
    std::vector<Part> parts;
};
const std::vector<OwnerLook> kOwnerLooks = {
    {"Bolt",
     {1.00f, 0.95f, 0.20f},
     {{"stock_ar_6", "clavicle_l", "left"},
      {"stock_ar_6", "clavicle_r", "right"},
      {"body_grenade_1", "spine_03", "front"}}},
    {"Mast",
     {0.95f, 0.95f, 0.95f},
     {{"barrel_sniper_2", "spine_03", "right", Axis::Up},
      {"prop_healthpack", "spine_03", "back"},
      {"accessory_pistol_1", "clavicle_l", "left"}}},
    {"Kite",
     {0.10f, 0.80f, 0.70f},
     {{"body_front_sniper_1", "spine_03", "back", Axis::Up}, {"scope_1", "clavicle_r", "right"}}},
    {"Wren",
     {1.00f, 0.50f, 0.75f},
     {{"barrel_grenade_1", "spine_03", "back"},
      {"barrel_grenade_1", "spine_03", "back"},
      {"prop_grenade", "thigh_r", "right"}}},
    {"Flint",
     {0.55f, 0.90f, 0.00f},
     {{"stock_2", "clavicle_l", "left"},
      {"prop_ammo_small", "spine_03", "back"},
      {"prop_grenade", "pelvis", "right"}}},
    {"Moss",
     {0.15f, 0.50f, 0.15f},
     {{"prop_barrel2_closed", "spine_03", "back"},
      {"accessory_pistol_1", "spine_03", "front"},
      {"prop_healthpack_tube", "thigh_l", "left"},
      {"prop_healthpack_tube", "thigh_r", "right"}}},
    {"Pike",
     {0.45f, 0.20f, 0.85f},
     {{"barrel_sniper_1", "clavicle_l", "left", Axis::Up},
      {"barrel_sniper_1", "clavicle_r", "right", Axis::Up},
      {"barrel_ar_3", "spine_03", "front"}}},
    {"Dune",
     {0.75f, 0.65f, 0.45f},
     {{"scope_2", "pelvis", "back", Axis::Across},
      {"gun_smg_ammo", "thigh_l", "left"},
      {"gun_smg_ammo", "thigh_r", "right"}}},
    {"Rook",
     {0.65f, 0.05f, 0.15f},
     {{"barrel_ar_1", "clavicle_l", "left"},
      {"barrel_ar_1", "clavicle_r", "right"},
      {"barrel_ar_3", "clavicle_l", "left"},
      {"barrel_ar_3", "clavicle_r", "right"}}},
    {"Vale",
     {0.50f, 1.00f, 0.65f},
     {{"body_pistol_3", "spine_03", "right", Axis::Up},
      {"prop_syringe", "pelvis", "front"},
      {"prop_healthpack_tube", "pelvis", "back"}}},
    {"Ember",
     {0.08f, 0.08f, 0.08f},
     {{"prop_barrel1", "spine_03", "back"}, {"body_smg_1", "spine_03", "front"}}},
    {"Quill",
     {0.90f, 0.10f, 0.80f},
     {{"body_front_sniper_3", "spine_03", "left"},
      {"body_sniper_2", "spine_03", "back"},
      {"body_front_sniper_3", "spine_03", "right"}}},
};

// The owner tunes the accent colours at T54. This is how far one may move before it is another
// colour: no two colours of the table are this near. A colour in linear light is further away, but
// not for Mast and Ember, which are almost white and almost black.
constexpr float kAccentRoom = 0.15f;

const attachments::Look &lookOf(const std::vector<attachments::Look> &looks,
                                std::string_view character) {
    for (const attachments::Look &look : looks) {
        if (look.name == character) {
            return look;
        }
    }
    FAIL("no such character");
    return looks.front();
}

// The bounds of an attachment on the body in its bind pose.
bodies::Bounds boundsOf(const Attachment &item) {
    const Model &model = attachments::modelOf(item.modelFile);
    return attachments::boundsOf(attachments::pointsOf(model, attachmentTransform(item, model)));
}

// On which side of the body a point is, seen from its middle.
std::string_view sideOf(glm::vec3 point) {
    if (std::abs(point.y) > std::abs(point.x)) {
        return point.y > 0.0f ? "left" : "right";
    }
    return point.x > 0.0f ? "front" : "back";
}

std::string textOf(const Attachment &item) {
    return std::format("{} on {} at the {}", item.modelFile, item.bone,
                       sideOf(boundsOf(item).centre()));
}
std::string textOf(const Part &part) {
    return std::format("attach_{}.glb on {} at the {}", part.name, part.bone, part.side);
}

template <typename List> std::vector<std::string> textsOf(const List &list) {
    std::vector<std::string> texts;
    for (const auto &item : list) {
        texts.push_back(textOf(item));
    }
    std::ranges::sort(texts);
    return texts;
}

std::string joined(const std::vector<std::string> &texts) {
    std::string line;
    for (const std::string &text : texts) {
        line += text + "; ";
    }
    return line;
}

// The largest difference of two colours in one part.
float distanceOf(glm::vec3 a, glm::vec3 b) {
    const glm::vec3 parts = glm::abs(a - b);
    return std::max({parts.r, parts.g, parts.b});
}

} // namespace

// Criterion A1.
TEST_CASE("look rows: every character has one whose body and attachments load and whose bones are "
          "in the body (table: every character)") {
    for (const attachments::Look &look : attachments::all()) {
        CAPTURE(look.name);
        const Model &body = bodies::models()[attachments::bodyOf(look.row)];
        const std::span<const Attachment> used = attachmentsOf(look.row);
        CHECK(!used.empty());
        REQUIRE(used.size() <= static_cast<std::size_t>(kMaxAttachments));
        for (std::size_t index = 0; index < look.row.attachments.size(); ++index) {
            CAPTURE(index);
            const Attachment &item = look.row.attachments[index];
            CHECK(item.modelFile.empty() == (index >= used.size())); // the used ones come first
            if (index < used.size()) {
                CHECK(used[index] == item);
                CHECK(!attachments::modelOf(item.modelFile).meshes.empty());
                CHECK(findBone(body, item.bone) >= 0);
                CHECK(item.scale > 0.0f); // below 0 it is inside out
            }
        }
    }
}

// Criterion A2 (PLAN 10, "Characters"; owner answer 2), and the worry "two characters that look the
// same". All characters have one body, so the parts and the colour must tell them apart.
TEST_CASE("look rows: no two characters have the same row or the same parts or accent colours that "
          "are close (every pair)") {
    const std::vector<attachments::Look> looks = attachments::all();
    const auto filesOf = [](const CharacterLook &look) {
        std::vector<std::string_view> files;
        for (const Attachment &item : attachmentsOf(look)) {
            files.push_back(item.modelFile);
        }
        std::ranges::sort(files);
        return files;
    };
    for (std::size_t one = 0; one < looks.size(); ++one) {
        for (std::size_t other = 0; other < one; ++other) {
            CAPTURE(looks[one].name);
            CAPTURE(looks[other].name);
            CHECK_FALSE(looks[one].row == looks[other].row);
            CHECK_FALSE(filesOf(looks[one].row) == filesOf(looks[other].row));
            CHECK(distanceOf(looks[one].row.accent, looks[other].row.accent) >= 0.1f);
        }
    }
}

// Owner answer 1, and the worries "an attachment on the wrong bone or on the wrong side or turned
// the wrong way" and "an accent colour of the wrong character".
TEST_CASE("look rows: each character has the accent colour and the parts that the owner accepted "
          "on their bones and sides (table: 12 characters)") {
    const std::vector<attachments::Look> looks = attachments::all();
    REQUIRE(looks.size() == kOwnerLooks.size());
    for (const OwnerLook &expected : kOwnerLooks) {
        CAPTURE(expected.character);
        const CharacterLook &row = lookOf(looks, expected.character).row;
        CAPTURE(scene::text(row.accent));
        CHECK(distanceOf(row.accent, expected.accent) < kAccentRoom);

        CHECK(joined(textsOf(attachmentsOf(row))) == joined(textsOf(expected.parts)));
        for (const Part &part : expected.parts) {
            for (const Attachment &item : attachmentsOf(row)) {
                if (part.longest == Axis::Any || textOf(item) != textOf(part)) {
                    continue;
                }
                CAPTURE(textOf(part));
                const bodies::Bounds bounds = boundsOf(item);
                const glm::vec3 size = bounds.maxs - bounds.mins;
                CAPTURE(scene::text(size));
                const int axis = part.longest == Axis::Up ? 2 : 1;
                CHECK(size[axis] > size[(axis + 1) % 3]);
                CHECK(size[axis] > size[(axis + 2) % 3]);
            }
        }
    }
}

// Criterion A5, and the worry "a player with no character that gets the look of the first one".
TEST_CASE(
    "look rows: an ID gives its own row and a player with no character has the first body and "
    "no attachment (table: every ID and 3 that are no character)") {
    const std::span<const CharacterLook> looks = characterLooks();
    REQUIRE(looks.size() == characterTable().size());
    for (std::size_t id = 0; id < looks.size(); ++id) {
        CAPTURE(id);
        CHECK(characterLook(static_cast<std::uint8_t>(id)) == looks[id]);
    }
    for (const std::size_t id : {std::size_t{kNone}, looks.size(), std::size_t{kNone} - 1}) {
        CAPTURE(id);
        REQUIRE(id >= looks.size());
        const CharacterLook &look = characterLook(static_cast<std::uint8_t>(id));
        CHECK(look.bodyFile == bodyFiles().front());
        CHECK(attachmentsOf(look).empty());
        for (const CharacterLook &character : looks) {
            CHECK(distanceOf(look.accent, character.accent) >= 0.1f);
        }
    }
}
