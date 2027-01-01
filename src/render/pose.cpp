#include "render/pose.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace p341 {

namespace {

glm::quat turnOf(glm::vec4 value) { return {value.w, value.x, value.y, value.z}; }

// Moves the bone of `track` to its place at `time`. Before the first key the first value counts,
// and after the last key the last one.
void applyTrack(const BoneTrack &track, float time, BonePlace &place) {
    const auto after = std::ranges::upper_bound(track.times, time) - track.times.begin();
    const std::size_t next = std::min(static_cast<std::size_t>(after), track.times.size() - 1);
    const std::size_t last = static_cast<std::size_t>(std::max<std::ptrdiff_t>(after - 1, 0));
    float share = 0.0f;
    if (!track.steps && next > last) {
        share = (time - track.times[last]) / (track.times[next] - track.times[last]);
    }
    const glm::vec4 from = track.values[last];
    const glm::vec4 to = track.values[next];
    switch (track.value) {
    case BoneValue::Pos:
        place.pos = glm::vec3(glm::mix(from, to, share));
        break;
    case BoneValue::Turn:
        place.turn = glm::slerp(turnOf(from), turnOf(to), share); // as glTF says
        break;
    case BoneValue::Scale:
        place.scale = glm::vec3(glm::mix(from, to, share));
        break;
    }
}

} // namespace

Pose clipPose(const Model &model, const ModelClip &clip, float seconds) {
    Pose pose;
    std::ranges::transform(model.bones, pose.bones.begin(), &ModelBone::rest);
    const float time = clip.seconds > 0.0f ? std::fmod(seconds, clip.seconds) : 0.0f;
    for (const BoneTrack &track : clip.tracks) {
        applyTrack(track, time, pose.bones[static_cast<std::size_t>(track.bone)]);
    }
    return pose;
}

Pose blendPoses(const Pose &from, const Pose &to, float share) {
    Pose pose;
    for (std::size_t bone = 0; bone < pose.bones.size(); ++bone) {
        const BonePlace &a = from.bones[bone];
        const BonePlace &b = to.bones[bone];
        pose.bones[bone] = {
            .pos = glm::mix(a.pos, b.pos, share),
            .turn = glm::slerp(a.turn, b.turn, share),
            .scale = glm::mix(a.scale, b.scale, share),
        };
    }
    return pose;
}

glm::mat4 boneToParent(const BonePlace &place) {
    const glm::mat4 moved = glm::translate(glm::mat4(1.0f), place.pos);
    return glm::scale(moved * glm::mat4_cast(place.turn), place.scale);
}

BoneMatrices bonesToModel(const Model &model, const Pose &pose) {
    BoneMatrices result;
    for (std::size_t index = 0; index < model.bones.size(); ++index) {
        const ModelBone &bone = model.bones[index];
        const glm::mat4 &parent =
            bone.parent < 0 ? bone.base : result.bones[static_cast<std::size_t>(bone.parent)];
        result.bones[index] = parent * boneToParent(pose.bones[index]);
    }
    return result;
}

BoneMatrices skinMatrices(const Model &model, const BoneMatrices &toModel) {
    BoneMatrices result;
    for (std::size_t bone = 0; bone < model.bones.size(); ++bone) {
        result.bones[bone] = toModel.bones[bone] * model.bones[bone].fromModel;
    }
    return result;
}

} // namespace p341
