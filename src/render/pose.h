#pragma once

#include "render/model_file.h"

#include <glm/glm.hpp>

#include <array>

namespace p341 {

// The bones of a model at one moment (PLAN 10). Nothing here needs a window, reads a clock or
// allocates memory. Only the first `bones.size()` entries of an array count.

struct Pose {
    std::array<BonePlace, kMaxBones> bones{}; // by bone index
};

struct BoneMatrices {
    std::array<glm::mat4, kMaxBones> bones{}; // by bone index
};

// The places of all bones at a time of the clip. The clip loops. `seconds` is 0 or more. A value
// with no track is that of the rest place.
Pose clipPose(const Model &model, const ModelClip &clip, float seconds);

// `from` for share 0 and `to` for share 1. Places and scales are blended linearly, turns by the
// shorter way.
Pose blendPoses(const Pose &from, const Pose &to, float share);

// From the axes of the bone to those of its parent.
glm::mat4 boneToParent(const BonePlace &place);

BoneMatrices bonesToModel(const Model &model, const Pose &pose); // from each bone to the model

// From the bind pose to the posed model: what the shader gets.
BoneMatrices skinMatrices(const Model &model, const BoneMatrices &toModel);

} // namespace p341
