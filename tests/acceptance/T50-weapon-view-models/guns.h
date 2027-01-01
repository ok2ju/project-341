#pragma once

// Helpers for the tests of T50: the weapon models of the game, and their points in the view and on
// the screen. The view has +X right, +Y up and -Z forward.

// First, so that the missing header of T50 is the first error of a program without the code.
#include "render/looks.h"

#include <doctest/doctest.h>

#include "render/camera.h"
#include "render/model_file.h"
#include "sim/weapon.h"

#include "acceptance/T08-world-rendering-and-camera/scene.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace guns {

inline const std::string kFolder = P341_ASSET_DIR "/models";

// The tolerance of plan.md for the front end of a model, in view units. For any other point it is
// scene::kTolerance.
inline constexpr float kFrontTolerance = 0.05f;

struct Window {
    int width;
    int height;
};
inline constexpr std::array<Window, 2> kWindows{{{1920, 1080}, {1024, 768}}}; // 16:9 and 4:3

// The place of the node `name` in `model`. The test stops when there is none.
inline glm::vec3 placeOf(const p341::Model &model, const std::string &name) {
    CAPTURE(name);
    const p341::ModelNode *node = p341::findNode(model, name);
    REQUIRE(node != nullptr);
    return glm::vec3(node->transform[3]);
}

inline glm::vec3 moved(const glm::mat4 &transform, glm::vec3 point) {
    return glm::vec3(transform * glm::vec4(point, 1.0f));
}

struct Gun {
    p341::WeaponLook look;
    p341::Model model;
    glm::mat4 toView{1.0f};
};

// The model of each weapon, by weapon ID. It reads each file of a look row with loadModel, so a
// fault of loadWeaponModels does not reach the other tests.
inline std::vector<Gun> all() {
    REQUIRE(!p341::weaponTable().empty());
    REQUIRE(p341::weaponLooks().size() == p341::weaponTable().size());
    std::vector<Gun> guns;
    for (const p341::WeaponLook &look : p341::weaponLooks()) {
        p341::ModelResult result = p341::loadModel(kFolder + "/" + std::string(look.modelFile));
        INFO(result.message);
        REQUIRE(result.ok);
        const glm::vec3 muzzle = placeOf(result.model, "muzzle");
        guns.push_back({look, result.model, p341::weaponViewTransform(look, muzzle)});
    }
    return guns;
}

// Every vertex of `model` after `transform`.
inline std::vector<glm::vec3> pointsOf(const p341::Model &model,
                                       const glm::mat4 &transform = glm::mat4(1.0f)) {
    std::vector<glm::vec3> points;
    for (const p341::ModelMesh &mesh : model.meshes) {
        for (const p341::ModelVertex &vertex : mesh.vertices) {
            points.push_back(moved(transform, vertex.position));
        }
    }
    REQUIRE(!points.empty());
    return points;
}

struct Bounds {
    glm::vec3 mins;
    glm::vec3 maxs;
};

inline Bounds boundsOf(const std::vector<glm::vec3> &points) {
    Bounds bounds{points.front(), points.front()};
    for (const glm::vec3 point : points) {
        bounds.mins = glm::min(bounds.mins, point);
        bounds.maxs = glm::max(bounds.maxs, point);
    }
    return bounds;
}

// Where a point of the view is on the screen: (0, 0) is the centre, (1, 1) the upper right corner.
// The point must be in front of the eye.
inline glm::vec2 onScreen(glm::vec3 point, Window window) {
    const glm::vec4 clip =
        p341::projectionMatrix(p341::kDefaultHorizontalFov, window.width, window.height) *
        glm::vec4(point, 1.0f);
    REQUIRE(clip.w > 0.0f);
    return glm::vec2(clip) / clip.w;
}

} // namespace guns
