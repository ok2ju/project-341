#include "render/looks.h"

#include "render/camera.h"

#include <glm/gtc/matrix_transform.hpp>

#include <array>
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

} // namespace p341
