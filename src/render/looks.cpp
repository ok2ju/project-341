#include "render/looks.h"

#include "render/camera.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <utility>

namespace p341 {

namespace {

// In the order of weaponTable(). A view is 13 to 16 units long, and that of the hand cannon 10. So
// the near plane does not cut into a gun.
constexpr std::array kLooks{
    WeaponLook{.modelFile = "weapon_base.glb", .viewScale = 0.52f},
    WeaponLook{.modelFile = "weapon_scatter_gun.glb", .viewScale = 0.50f},
    WeaponLook{.modelFile = "weapon_long_rifle.glb", .viewScale = 0.44f},
    WeaponLook{.modelFile = "weapon_rail.glb", .viewScale = 0.45f},
    WeaponLook{.modelFile = "weapon_launcher.glb", .viewScale = 0.50f},
    WeaponLook{.modelFile = "weapon_lobber.glb", .viewScale = 0.52f},
    WeaponLook{.modelFile = "weapon_lance.glb", .viewScale = 0.60f},
    WeaponLook{.modelFile = "weapon_coil_gun.glb", .viewScale = 0.40f},
    WeaponLook{.modelFile = "weapon_stinger.glb", .viewScale = 0.58f},
    WeaponLook{.modelFile = "weapon_hand_cannon.glb", .viewScale = 0.67f},
    WeaponLook{.modelFile = "weapon_dart_gun.glb", .viewScale = 0.53f},
    WeaponLook{.modelFile = "weapon_choke_gun.glb", .viewScale = 0.59f},
    WeaponLook{.modelFile = "weapon_thumper.glb", .viewScale = 0.55f},
};

constexpr std::string_view kBodyFile = "body.glb"; // one body for all (decision 762)

// In the order of characterTable(). The pack on a back leans with its top to the back, because the
// chest of a crouched player leans forward and a high part would enter the head box.
constexpr std::array kCharacterLooks{
    // Bolt
    CharacterLook{
        .bodyFile = kBodyFile,
        .accent = {1.0f, 0.95f, 0.2f},
        .attachments =
            {
                Attachment{
                    .modelFile = "attach_stock_ar_6.glb",
                    .bone = "clavicle_l",
                    .place = {-1.5f, 11.6f, 22.5f},
                    .turn = {0.0f, 0.0f, 90.0f},
                    .scale = 0.65f,
                },
                Attachment{
                    .modelFile = "attach_stock_ar_6.glb",
                    .bone = "clavicle_r",
                    .place = {-1.5f, -12.1f, 22.5f},
                    .turn = {0.0f, 0.0f, -90.0f},
                    .scale = 0.65f,
                },
                Attachment{
                    .modelFile = "attach_body_grenade_1.glb",
                    .bone = "spine_03",
                    .place = {4.4f, 0.0f, 14.0f},
                    .turn = {0.0f, 0.0f, 90.0f},
                    .scale = 0.4f,
                },
            },
    },
    // Mast
    CharacterLook{
        .bodyFile = kBodyFile,
        .accent = {0.95f, 0.95f, 0.95f},
        .attachments =
            {
                Attachment{
                    .modelFile = "attach_barrel_sniper_2.glb",
                    .bone = "spine_03",
                    .place = {-4.6f, -9.7f, 21.5f},
                    .turn = {0.0f, -90.0f, 90.0f},
                    .scale = 1.0f,
                },
                Attachment{
                    .modelFile = "attach_prop_healthpack.glb",
                    .bone = "spine_03",
                    .place = {-4.9f, 0.0f, 11.6f},
                    .turn = {-38.0f, 0.0f, 90.0f},
                    .scale = 0.55f,
                },
                Attachment{
                    .modelFile = "attach_accessory_pistol_1.glb",
                    .bone = "clavicle_l",
                    .place = {-0.5f, 10.8f, 20.5f},
                    .turn = {0.0f, 0.0f, 0.0f},
                    .scale = 0.7f,
                },
            },
    },
    // Kite
    CharacterLook{
        .bodyFile = kBodyFile,
        .accent = {0.1f, 0.8f, 0.7f},
        .attachments =
            {
                Attachment{
                    .modelFile = "attach_body_front_sniper_1.glb",
                    .bone = "spine_03",
                    .place = {-6.7f, 0.0f, 14.8f},
                    .turn = {90.0f, -132.0f, 0.0f},
                    .scale = 0.45f,
                },
                Attachment{
                    .modelFile = "attach_scope_1.glb",
                    .bone = "clavicle_r",
                    .place = {-2.0f, -10.2f, 22.6f},
                    .turn = {0.0f, 0.0f, 0.0f},
                    .scale = 0.6f,
                },
            },
    },
    // Wren
    CharacterLook{
        .bodyFile = kBodyFile,
        .accent = {1.0f, 0.5f, 0.75f},
        .attachments =
            {
                Attachment{
                    .modelFile = "attach_barrel_grenade_1.glb",
                    .bone = "spine_03",
                    .place = {-4.3f, 3.2f, 11.5f},
                    .turn = {90.0f, -115.0f, 0.0f},
                    .scale = 0.36f,
                },
                Attachment{
                    .modelFile = "attach_barrel_grenade_1.glb",
                    .bone = "spine_03",
                    .place = {-4.3f, -3.2f, 11.5f},
                    .turn = {90.0f, -115.0f, 0.0f},
                    .scale = 0.36f,
                },
                Attachment{
                    .modelFile = "attach_prop_grenade.glb",
                    .bone = "thigh_r",
                    .place = {0.0f, -5.6f, 0.0f},
                    .turn = {0.0f, 0.0f, -90.0f},
                    .scale = 1.0f,
                },
            },
    },
    // Flint
    CharacterLook{
        .bodyFile = kBodyFile,
        .accent = {0.55f, 0.9f, 0.0f},
        .attachments =
            {
                Attachment{
                    .modelFile = "attach_stock_2.glb",
                    .bone = "clavicle_l",
                    .place = {-2.0f, 10.0f, 22.0f},
                    .turn = {0.0f, 90.0f, 0.0f},
                    .scale = 0.42f,
                },
                Attachment{
                    .modelFile = "attach_prop_ammo_small.glb",
                    .bone = "spine_03",
                    .place = {-6.8f, 0.0f, 12.8f},
                    .turn = {0.0f, 15.0f, 180.0f},
                    .scale = 0.6f,
                },
                Attachment{
                    .modelFile = "attach_prop_grenade.glb",
                    .bone = "pelvis",
                    .place = {-2.0f, -5.2f, 4.0f},
                    .turn = {0.0f, 0.0f, -90.0f},
                    .scale = 1.0f,
                },
            },
    },
    // Moss
    CharacterLook{
        .bodyFile = kBodyFile,
        .accent = {0.15f, 0.5f, 0.15f},
        .attachments =
            {
                Attachment{
                    .modelFile = "attach_prop_barrel2_closed.glb",
                    .bone = "spine_03",
                    .place = {-7.0f, 0.0f, 12.4f},
                    .turn = {90.0f, 0.0f, 0.0f},
                    .scale = 0.48f,
                },
                Attachment{
                    .modelFile = "attach_accessory_pistol_1.glb",
                    .bone = "spine_03",
                    .place = {4.2f, 0.0f, 15.0f},
                    .turn = {0.0f, 0.0f, 90.0f},
                    .scale = 0.7f,
                },
                Attachment{
                    .modelFile = "attach_prop_healthpack_tube.glb",
                    .bone = "thigh_l",
                    .place = {0.0f, 5.9f, -1.0f},
                    .turn = {0.0f, 0.0f, 0.0f},
                    .scale = 0.9f,
                },
                Attachment{
                    .modelFile = "attach_prop_healthpack_tube.glb",
                    .bone = "thigh_r",
                    .place = {0.0f, -5.9f, -1.0f},
                    .turn = {0.0f, 0.0f, 0.0f},
                    .scale = 0.9f,
                },
            },
    },
    // Pike
    CharacterLook{
        .bodyFile = kBodyFile,
        .accent = {0.45f, 0.2f, 0.85f},
        .attachments =
            {
                Attachment{
                    .modelFile = "attach_barrel_sniper_1.glb",
                    .bone = "clavicle_l",
                    .place = {-2.0f, 9.2f, 26.0f},
                    .turn = {0.0f, -90.0f, 90.0f},
                    .scale = 0.38f,
                },
                Attachment{
                    .modelFile = "attach_barrel_sniper_1.glb",
                    .bone = "clavicle_r",
                    .place = {-2.0f, -9.4f, 26.0f},
                    .turn = {0.0f, -90.0f, 90.0f},
                    .scale = 0.38f,
                },
                Attachment{
                    .modelFile = "attach_barrel_ar_3.glb",
                    .bone = "spine_03",
                    .place = {4.4f, 0.0f, 14.5f},
                    .turn = {0.0f, -90.0f, 90.0f},
                    .scale = 0.7f,
                },
            },
    },
    // Dune
    CharacterLook{
        .bodyFile = kBodyFile,
        .accent = {0.75f, 0.65f, 0.45f},
        .attachments =
            {
                Attachment{
                    .modelFile = "attach_scope_2.glb",
                    .bone = "pelvis",
                    .place = {-4.4f, 0.0f, 7.0f},
                    .turn = {0.0f, 0.0f, 90.0f},
                    .scale = 0.75f,
                },
                Attachment{
                    .modelFile = "attach_gun_smg_ammo.glb",
                    .bone = "thigh_l",
                    .place = {0.0f, 5.3f, 0.0f},
                    .turn = {0.0f, 0.0f, 0.0f},
                    .scale = 1.0f,
                },
                Attachment{
                    .modelFile = "attach_gun_smg_ammo.glb",
                    .bone = "thigh_r",
                    .place = {0.0f, -5.3f, 0.0f},
                    .turn = {0.0f, 0.0f, 0.0f},
                    .scale = 1.0f,
                },
            },
    },
    // Rook
    CharacterLook{
        .bodyFile = kBodyFile,
        .accent = {0.65f, 0.05f, 0.15f},
        .attachments =
            {
                Attachment{
                    .modelFile = "attach_barrel_ar_1.glb",
                    .bone = "clavicle_l",
                    .place = {-4.0f, 10.3f, 23.8f},
                    .turn = {0.0f, -90.0f, 90.0f},
                    .scale = 0.5f,
                },
                Attachment{
                    .modelFile = "attach_barrel_ar_1.glb",
                    .bone = "clavicle_r",
                    .place = {-4.0f, -11.0f, 23.8f},
                    .turn = {0.0f, -90.0f, 90.0f},
                    .scale = 0.5f,
                },
                Attachment{
                    .modelFile = "attach_barrel_ar_3.glb",
                    .bone = "clavicle_l",
                    .place = {1.0f, 11.2f, 23.0f},
                    .turn = {0.0f, -90.0f, 90.0f},
                    .scale = 0.5f,
                },
                Attachment{
                    .modelFile = "attach_barrel_ar_3.glb",
                    .bone = "clavicle_r",
                    .place = {1.0f, -10.5f, 23.0f},
                    .turn = {0.0f, -90.0f, 90.0f},
                    .scale = 0.5f,
                },
            },
    },
    // Vale
    CharacterLook{
        .bodyFile = kBodyFile,
        .accent = {0.5f, 1.0f, 0.65f},
        .attachments =
            {
                Attachment{
                    .modelFile = "attach_body_pistol_3.glb",
                    .bone = "spine_03",
                    .place = {-5.0f, -10.6f, 17.5f},
                    .turn = {0.0f, -90.0f, 90.0f},
                    .scale = 0.65f,
                },
                Attachment{
                    .modelFile = "attach_prop_syringe.glb",
                    .bone = "pelvis",
                    .place = {3.4f, 0.0f, 6.0f},
                    .turn = {90.0f, 0.0f, 0.0f},
                    .scale = 0.5f,
                },
                Attachment{
                    .modelFile = "attach_prop_healthpack_tube.glb",
                    .bone = "pelvis",
                    .place = {-4.2f, 0.0f, 6.0f},
                    .turn = {90.0f, 0.0f, 0.0f},
                    .scale = 0.7f,
                },
            },
    },
    // Ember
    CharacterLook{
        .bodyFile = kBodyFile,
        .accent = {0.08f, 0.08f, 0.08f},
        .attachments =
            {
                Attachment{
                    .modelFile = "attach_prop_barrel1.glb",
                    .bone = "spine_03",
                    .place = {-8.4f, 0.0f, 13.8f},
                    .turn = {0.0f, -52.0f, 0.0f},
                    .scale = 0.34f,
                },
                Attachment{
                    .modelFile = "attach_body_smg_1.glb",
                    .bone = "spine_03",
                    .place = {4.7f, 0.0f, 14.0f},
                    .turn = {0.0f, 0.0f, 90.0f},
                    .scale = 0.45f,
                },
            },
    },
    // Quill
    CharacterLook{
        .bodyFile = kBodyFile,
        .accent = {0.9f, 0.1f, 0.8f},
        .attachments =
            {
                Attachment{
                    .modelFile = "attach_body_front_sniper_3.glb",
                    .bone = "spine_03",
                    .place = {-5.0f, 10.0f, 21.0f},
                    .turn = {0.0f, -90.0f, 90.0f},
                    .scale = 0.42f,
                },
                Attachment{
                    .modelFile = "attach_body_sniper_2.glb",
                    .bone = "spine_03",
                    .place = {-5.8f, 0.0f, 13.0f},
                    .turn = {90.0f, -128.0f, 0.0f},
                    .scale = 0.35f,
                },
                Attachment{
                    .modelFile = "attach_body_front_sniper_3.glb",
                    .bone = "spine_03",
                    .place = {-5.0f, -10.4f, 21.0f},
                    .turn = {0.0f, -90.0f, 90.0f},
                    .scale = 0.42f,
                },
            },
    },
};

// Of a player with no character: the grey of the body file.
constexpr CharacterLook kPlainLook{.bodyFile = kBodyFile, .accent = {0.27f, 0.27f, 0.29f}};

} // namespace

std::span<const WeaponLook> weaponLooks() { return kLooks; }

glm::mat4 weaponViewTransform(const WeaponLook &look, glm::vec3 muzzle) {
    const glm::mat4 place = glm::translate(glm::mat4(1.0f), kMuzzlePoint);
    const glm::mat4 scaled = glm::scale(place, glm::vec3(look.viewScale));
    // The barrel along +X then points forward, as the view of a player with yaw 0.
    return glm::translate(scaled * viewMatrix(Camera{}), -muzzle);
}

WeaponModels loadWeaponModels(std::string_view dir) {
    WeaponModels weapons;
    for (const WeaponLook &look : weaponLooks()) {
        const std::string path = std::string(dir) + "/" + std::string(look.modelFile);
        ModelResult result = loadModel(path);
        if (!result.ok) {
            return {.ok = false, .message = std::move(result.message), .models = {}};
        }
        for (const std::string_view node : {"muzzle", "grip"}) {
            if (findNode(result.model, node) == nullptr) {
                return {
                    .ok = false,
                    .message = "the weapon model has no node " + std::string(node) + ": " + path,
                    .models = {},
                };
            }
        }
        weapons.models.push_back(std::move(result.model));
    }
    weapons.ok = true;
    return weapons;
}

glm::mat4 weaponInHand(const glm::mat4 &hand, const glm::mat4 &heldHand, glm::vec3 grip) {
    const glm::mat3 turn = glm::mat3(hand) * glm::inverse(glm::mat3(heldHand));
    glm::mat4 result(turn);
    result[3] = glm::vec4(glm::vec3(hand[3]) - (turn * grip), 1.0f);
    return result;
}

std::span<const CharacterLook> characterLooks() { return kCharacterLooks; }

const CharacterLook &characterLook(uint8_t character) {
    return character < kCharacterLooks.size() ? kCharacterLooks[character] : kPlainLook;
}

std::span<const Attachment> attachmentsOf(const CharacterLook &look) {
    const auto used = std::ranges::count_if(
        look.attachments, [](const Attachment &item) { return !item.modelFile.empty(); });
    return std::span(look.attachments).first(static_cast<std::size_t>(used));
}

glm::mat4 attachmentTransform(const Attachment &attachment, const Model &model) {
    glm::vec3 mins(std::numeric_limits<float>::max());
    glm::vec3 maxs(std::numeric_limits<float>::lowest());
    for (const ModelMesh &mesh : model.meshes) {
        for (const ModelVertex &vertex : mesh.vertices) {
            mins = glm::min(mins, vertex.position);
            maxs = glm::max(maxs, vertex.position);
        }
    }
    glm::mat4 result = glm::translate(glm::mat4(1.0f), attachment.place);
    result = glm::rotate(result, glm::radians(attachment.turn.z), glm::vec3(0.0f, 0.0f, 1.0f));
    result = glm::rotate(result, glm::radians(attachment.turn.y), glm::vec3(0.0f, 1.0f, 0.0f));
    result = glm::rotate(result, glm::radians(attachment.turn.x), glm::vec3(1.0f, 0.0f, 0.0f));
    result = glm::scale(result, glm::vec3(attachment.scale));
    constexpr float kHalf = 0.5f;
    return glm::translate(result, -(mins + maxs) * kHalf);
}

CharacterModels loadCharacterModels(std::string_view dir, const Model &body) {
    const auto refused = [](std::string message) {
        CharacterModels result;
        result.message = std::move(message);
        return result;
    };
    CharacterModels characters;
    std::vector<std::string_view> files; // of `characters.models`
    for (const CharacterLook &look : characterLooks()) {
        std::vector<PlacedAttachment> &placed = characters.attachments.emplace_back();
        for (const Attachment &attachment : attachmentsOf(look)) {
            const std::string path = std::string(dir) + "/" + std::string(attachment.modelFile);
            const int bone = findBone(body, attachment.bone);
            if (bone < 0) {
                return refused("the body model has no bone " + std::string(attachment.bone) +
                               " for the attachment " + path);
            }
            const auto file = std::ranges::find(files, attachment.modelFile);
            const auto index = static_cast<std::size_t>(file - files.begin());
            if (file == files.end()) {
                ModelResult result = loadModel(path);
                if (!result.ok) {
                    return refused(std::move(result.message));
                }
                files.push_back(attachment.modelFile);
                characters.models.push_back(std::move(result.model));
            }
            placed.push_back({
                .model = static_cast<int>(index),
                .bone = bone,
                .transform = attachmentTransform(attachment, characters.models[index]),
            });
        }
    }
    characters.ok = true;
    return characters;
}

} // namespace p341
