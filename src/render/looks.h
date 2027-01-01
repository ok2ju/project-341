#pragma once

#include "render/model_file.h"

#include <glm/glm.hpp>

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace p341 {

// The models of the weapons and their place in the view (PLAN 10). Nothing here needs a window.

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

} // namespace p341
