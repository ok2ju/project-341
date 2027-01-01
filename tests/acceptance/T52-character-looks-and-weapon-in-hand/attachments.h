#pragma once

// Helpers for the tests of T52: the attachment models of the game and their points on a posed body.
// The bodies and the fixture skeleton come from the locked folder of T51. A body has the axes of a
// player with yaw 0: +X in front, +Y to the left, +Z up, and the player origin at (0, 0, 0).

#include "render/looks.h"

#include <doctest/doctest.h>

#include "render/body.h"
#include "render/model_file.h"
#include "render/pose.h"
#include "sim/character.h"

#include "acceptance/T49-model-loading/gltf_text.h"
#include "acceptance/T51-skinned-characters/bodies.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace attachments {

// The first error of a program without the code must be a name that plan.md gives.
using p341::Attachment;
using p341::CharacterLook;

inline const std::string kFolder = P341_ASSET_DIR "/models";

// The model of an attachment. It reads each file once with loadModel, so a fault of
// loadCharacterModels does not reach the other tests.
inline const p341::Model &modelOf(std::string_view file) {
    static std::map<std::string, p341::Model, std::less<>> read;
    const auto found = read.find(file);
    if (found != read.end()) {
        return found->second;
    }
    const std::string name(file);
    return read.emplace(name, gltf::goodModel(kFolder + "/" + name)).first->second;
}

// The look of each character, by ID, with the code name for the messages.
struct Look {
    std::string name;
    CharacterLook row;
};
inline std::vector<Look> all() {
    REQUIRE(!p341::characterTable().empty());
    REQUIRE(p341::characterLooks().size() == p341::characterTable().size());
    std::vector<Look> looks;
    for (std::size_t id = 0; id < p341::characterTable().size(); ++id) {
        looks.push_back(
            {std::string(p341::characterTable()[id].codeName), p341::characterLooks()[id]});
    }
    return looks;
}

// The index of the body of `look` in bodyFiles(), bodies::models() and bodies::all().
inline std::size_t bodyOf(const CharacterLook &look) {
    for (std::size_t body = 0; body < p341::bodyFiles().size(); ++body) {
        if (p341::bodyFiles()[body] == look.bodyFile) {
            return body;
        }
    }
    FAIL("the look names no body of bodyFiles()");
    return 0;
}

inline std::vector<glm::vec3> pointsOf(const p341::Model &model, const glm::mat4 &transform) {
    std::vector<glm::vec3> points;
    for (const p341::ModelMesh &mesh : model.meshes) {
        for (const p341::ModelVertex &vertex : mesh.vertices) {
            points.push_back(rig::moved(transform, vertex.position));
        }
    }
    REQUIRE(!points.empty());
    return points;
}

inline bodies::Bounds boundsOf(const std::vector<glm::vec3> &points) {
    bodies::Bounds bounds;
    for (const glm::vec3 point : points) {
        bounds.add(point);
    }
    return bounds;
}

// The vertices of `attachment` on `body`, whose bones are at `toModel`. They have the order of
// pointsOf.
inline std::vector<glm::vec3> placed(const Attachment &attachment, const p341::Model &body,
                                     const p341::BoneMatrices &toModel) {
    const p341::Model &model = modelOf(attachment.modelFile);
    const p341::BoneMatrices skin = p341::skinMatrices(body, toModel);
    return pointsOf(model, skin.bones[rig::boneOf(body, attachment.bone)] *
                               p341::attachmentTransform(attachment, model));
}

} // namespace attachments
