#include "render/body.h"

#include "sim/view.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

namespace p341 {

namespace {

// By BodyState. The speed of a moving clip is that of the foot on the floor, in tools/blender.
constexpr std::array kClipRows{
    ClipRow{.clip = "idle"},
    ClipRow{.clip = "run_forward", .speed = 183.0f},
    ClipRow{.clip = "run_back", .speed = 183.0f},
    ClipRow{.clip = "run_left", .speed = 183.0f},
    ClipRow{.clip = "run_right", .speed = 183.0f},
    ClipRow{.clip = "air"},
    ClipRow{.clip = "crouch_idle"},
    ClipRow{.clip = "crouch_move", .speed = 23.0f},
};
static_assert(kClipRows.size() == kBodyStateCount);

constexpr std::array<std::string_view, 1> kBodyFiles{"body.glb"};

constexpr std::array<std::string_view, 3> kSpineBones{"spine_01", "spine_02", "spine_03"};
constexpr std::array<std::string_view, 2> kClavicleBones{"clavicle_l", "clavicle_r"};
constexpr std::array<std::string_view, 2> kUpperArmBones{"upperarm_l", "upperarm_r"};

// A run with more speed to the side than this share of the speed ahead is a run to the side. It is
// a little above 1, so that an exact diagonal does not change its clip in each tick.
constexpr float kDiagonal = 1.01f;

// The blend time stops here, so that the sum stays small. playerBones goes back by one tick, and
// the blend must then still be at its end.
constexpr float kMaxBlendSeconds = kBlendSeconds * 2.0f;

// A turn around it by a positive angle raises what is in front.
constexpr glm::vec3 kPitchAxis{0.0f, -1.0f, 0.0f};

float speedOf(const PlayerState &player, MatchPhase phase) {
    return phase == MatchPhase::MatchEnd ? 0.0f : glm::length(glm::vec2(player.velocity));
}

float wrapped(float phase) { return phase - std::floor(phase); }

const ModelClip &clipOf(const Body &body, BodyState state) {
    const int clip = body.clips[static_cast<std::size_t>(state)];
    return body.model.clips[static_cast<std::size_t>(clip)];
}

// The pose of the clip and of the blend, `back` ticks before the last one. `back` is 0 to 1.
Pose motionPose(const Body &body, const PlayerMotion &motion, float back) {
    const ModelClip &clip = clipOf(body, motion.state);
    const float phase = wrapped(motion.phase - (back * motion.phaseStep));
    const Pose pose = clipPose(body.model, clip, phase * clip.seconds);
    const float share = blendShare(motion.blendSeconds - (back * kTickSeconds));
    return share < 1.0f ? blendPoses(motion.from, pose, share) : pose;
}

// The motion of a player at the start of a life, with no blend.
PlayerMotion firstMotion(std::size_t slot, BodyState state) {
    PlayerMotion motion;
    motion.isLiving = true;
    motion.state = state;
    // The players of a team do not march in step.
    motion.phase = static_cast<float>(slot) / static_cast<float>(kMaxPlayers);
    return motion;
}

// Turns what `matrix` places around the place of its bone, in the axes of the model.
glm::mat4 pitched(const glm::mat4 &matrix, float radians) {
    glm::mat4 result = glm::rotate(glm::mat4(1.0f), radians, kPitchAxis) * matrix;
    result[3] = matrix[3];
    return result;
}

// Fills `places` with the bones of these names. Returns the first name that is missing, or nothing.
template <std::size_t Count>
std::string_view findBones(const Model &model, const std::array<std::string_view, Count> &names,
                           std::array<int, Count> &places) {
    for (std::size_t index = 0; index < Count; ++index) {
        places[index] = findBone(model, names[index]);
        if (places[index] < 0) {
            return names[index];
        }
    }
    return {};
}

} // namespace

const ClipRow &clipRow(BodyState state) { return kClipRows[static_cast<std::size_t>(state)]; }

BodyState bodyState(const PlayerState &player, MatchPhase phase) {
    if (!player.grounded) {
        return BodyState::Air;
    }
    const bool moves = speedOf(player, phase) >= kIdleSpeed;
    if (player.crouched) {
        return moves ? BodyState::CrouchMove : BodyState::CrouchIdle;
    }
    if (!moves) {
        return BodyState::Idle;
    }
    const float ahead = glm::dot(player.velocity, viewForward(player.yaw, 0.0f));
    const float right = glm::dot(player.velocity, viewRight(player.yaw));
    if (std::abs(right) > std::abs(ahead) * kDiagonal) {
        return right > 0.0f ? BodyState::RunRight : BodyState::RunLeft;
    }
    return ahead > 0.0f ? BodyState::RunForward : BodyState::RunBack;
}

float clipRate(const ClipRow &row, float speed) {
    return row.speed > 0.0f ? std::clamp(speed / row.speed, kMinClipRate, kMaxClipRate) : 1.0f;
}

float blendShare(float seconds) { return std::clamp(seconds / kBlendSeconds, 0.0f, 1.0f); }

std::span<const std::string_view> bodyFiles() { return kBodyFiles; }

BodyResult loadBody(std::string_view path) {
    const auto refused = [&](std::string_view kind, std::string_view name) {
        return BodyResult{
            .ok = false,
            .message = "the body model has no " + std::string(kind) + " " + std::string(name) +
                       ": " + std::string(path),
            .body = {},
        };
    };
    ModelResult file = loadModel(path);
    if (!file.ok) {
        return {.ok = false, .message = std::move(file.message), .body = {}};
    }
    BodyResult result{.ok = true, .message = {}, .body = {}};
    Body &body = result.body;
    body.model = std::move(file.model);
    const Model &model = body.model;

    std::array<int, kClavicleBones.size()> clavicles{};
    std::array<int, 1> hand{};
    for (const std::string_view missing : {
             findBones(model, kSpineBones, body.spine),
             findBones(model, kClavicleBones, clavicles),
             findBones(model, kUpperArmBones, body.upperArms),
             findBones(model, std::array{kHandBone}, hand),
         }) {
        if (!missing.empty()) {
            return refused("bone", missing);
        }
    }
    for (std::size_t state = 0; state < kClipRows.size(); ++state) {
        body.clips[state] = findClip(model, kClipRows[state].clip);
        if (body.clips[state] < 0) {
            return refused("clip", kClipRows[state].clip);
        }
    }
    const int hold = findClip(model, kHoldClip);
    if (hold < 0) {
        return refused("clip", kHoldClip);
    }
    body.hold = clipPose(model, model.clips[static_cast<std::size_t>(hold)], 0.0f);

    const BoneMatrices held = bonesToModel(model, body.hold);
    for (std::size_t arm = 0; arm < body.upperArms.size(); ++arm) {
        body.upperArmHolds[arm] = held.bones[static_cast<std::size_t>(body.upperArms[arm])];
    }
    body.hand = hand.front();
    body.heldHand = held.bones[static_cast<std::size_t>(body.hand)];
    for (std::size_t bone = 0; bone < model.bones.size(); ++bone) { // a parent comes first
        const int parent = model.bones[bone].parent;
        body.isArm[bone] =
            std::ranges::find(clavicles, static_cast<int>(bone)) != clavicles.end() ||
            (parent >= 0 && body.isArm[static_cast<std::size_t>(parent)]);
    }
    return result;
}

void tickBodies(BodyMotions &motions, const Body &body, const WorldState &state) {
    for (std::size_t slot = 0; slot < motions.players.size(); ++slot) {
        PlayerMotion &motion = motions.players[slot];
        const PlayerState &player = state.players[slot];
        if (!player.active || !player.alive) {
            motion.isLiving = false;
            continue;
        }
        const BodyState next = bodyState(player, state.phase);
        if (!motion.isLiving) {
            motion = firstMotion(slot, next);
        } else if (next != motion.state) {
            motion.from = motionPose(body, motion, 0.0f);
            motion.state = next; // the phase stays, so the legs keep their step
            motion.blendSeconds = 0.0f;
        }
        const float seconds = clipOf(body, next).seconds;
        const float rate = clipRate(clipRow(next), speedOf(player, state.phase));
        motion.phaseStep = seconds > 0.0f ? rate * kTickSeconds / seconds : 0.0f;
        motion.phase = wrapped(motion.phase + motion.phaseStep);
        motion.blendSeconds = std::min(motion.blendSeconds + kTickSeconds, kMaxBlendSeconds);
    }
}

BoneMatrices playerBones(const Body &body, const BodyMotions &motions, const WorldState &current,
                         int slot, float alpha) {
    const auto player = static_cast<std::size_t>(slot);
    const PlayerMotion &motion = motions.players[player];
    // A frame can come before the first tick of a match. There is no tick to go back to then.
    const Pose pose =
        motion.isLiving
            ? motionPose(body, motion, 1.0f - alpha)
            : motionPose(body,
                         firstMotion(player, bodyState(current.players[player], current.phase)),
                         0.0f);
    const float pitch = glm::radians(current.players[player].pitch);
    const float spinePitch = pitch * kSpineShare / static_cast<float>(body.spine.size());

    BoneMatrices result;
    for (std::size_t index = 0; index < body.model.bones.size(); ++index) {
        const ModelBone &bone = body.model.bones[index];
        const glm::mat4 &parent =
            bone.parent < 0 ? bone.base : result.bones[static_cast<std::size_t>(bone.parent)];
        const Pose &source = body.isArm[index] ? body.hold : pose;
        glm::mat4 &matrix = result.bones[index];
        matrix = parent * boneToParent(source.bones[index]);

        const int id = static_cast<int>(index);
        if (std::ranges::find(body.spine, id) != body.spine.end()) {
            matrix = pitched(matrix, spinePitch);
        }
        // The upper arms keep their turn in the model, so the gun points where the player looks,
        // also when the chest leans or turns.
        for (std::size_t arm = 0; arm < body.upperArms.size(); ++arm) {
            if (body.upperArms[arm] == id) {
                glm::mat4 held = body.upperArmHolds[arm];
                held[3] = matrix[3];
                matrix = pitched(held, pitch);
            }
        }
    }
    return result;
}

} // namespace p341
