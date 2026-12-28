#include "render/models.h"

#include "render/camera.h"
#include "sim/trace.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace p341 {

namespace {

// Of a model with yaw 0, which looks along +X.
constexpr glm::vec3 kLeftAxis{0.0f, 1.0f, 0.0f};
constexpr glm::vec3 kUpAxis{0.0f, 0.0f, 1.0f};

// Half sizes in units [tune]. The torso and the legs turn inside the body box, so each corner stays
// within 15 units of the axis through the origin.
constexpr float kTorsoHalfDepth = 6.0f;
constexpr float kTorsoHalfWidth = 12.0f;
constexpr float kLegHalfDepth = 5.0f;
constexpr float kLegInnerSide = 1.0f; // from the middle of the model
constexpr float kLegOuterSide = 11.0f;

constexpr float kTorsoTwist = 0.4f; // of the angle of the legs [tune]

struct BoxSize {
    glm::vec3 mins;
    glm::vec3 maxs;
};

// The body, the barrel and the grip of the weapon in hand, in camera space [tune]. A tracer starts
// at the end of the barrel (effects.cpp).
constexpr auto kWeaponBoxes = std::to_array<BoxSize>({
    {.mins = {3.0f, -4.6f, -12.0f}, .maxs = {4.6f, -2.6f, -5.0f}},
    {.mins = {3.4f, -3.6f, -20.0f}, .maxs = {4.2f, -2.8f, -12.0f}},
    {.mins = {3.3f, -5.8f, -10.0f}, .maxs = {4.3f, -4.6f, -8.0f}},
});
static_assert(kWeaponBoxes.size() <= kMaxWeaponViewParts);
constexpr glm::vec3 kWeaponColor{0.45f, 0.45f, 0.47f};

// Moves the box from (0, 0, 0) to (1, 1, 1) to the box from `mins` to `maxs`.
glm::mat4 boxTransform(glm::vec3 mins, glm::vec3 maxs) {
    return glm::scale(glm::translate(glm::mat4(1.0f), mins), maxs - mins);
}

glm::mat4 turn(float degrees, glm::vec3 axis) {
    return glm::rotate(glm::mat4(1.0f), glm::radians(degrees), axis);
}

PlayerModel playerModel(int slot, const PlayerState &player, glm::vec3 origin, float swing) {
    const HitVolumes volumes = hitVolumes(player.crouched);
    const float feet = volumes.bodyMins.z;
    const float split = volumes.legSplitZ;
    const glm::mat4 place = glm::translate(glm::mat4(1.0f), origin);
    const glm::mat4 body = place * turn(player.yaw, kUpAxis);
    // A leg turns around the hip, at the height of the split.
    const glm::mat4 hip = glm::translate(body, kUpAxis * split);

    PlayerModel model{.slot = static_cast<uint8_t>(slot)};
    model.parts[kPartHead].transform = place * boxTransform(volumes.headMins, volumes.headMaxs);
    model.parts[kPartTorso].transform =
        body * turn(-swing * kTorsoTwist, kUpAxis) *
        boxTransform({-kTorsoHalfDepth, -kTorsoHalfWidth, split},
                     {kTorsoHalfDepth, kTorsoHalfWidth, volumes.headMins.z});
    model.parts[kPartLeftLeg].transform =
        hip * turn(swing, kLeftAxis) *
        boxTransform({-kLegHalfDepth, kLegInnerSide, feet - split},
                     {kLegHalfDepth, kLegOuterSide, 0.0f});
    model.parts[kPartRightLeg].transform =
        hip * turn(-swing, kLeftAxis) *
        boxTransform({-kLegHalfDepth, -kLegOuterSide, feet - split},
                     {kLegHalfDepth, -kLegInnerSide, 0.0f});
    for (BoxPart &part : model.parts) {
        part.color = teamColor(teamOf(slot));
    }
    return model;
}

} // namespace

float legSwing(const WorldState &state, int slot) {
    const PlayerState &player = state.players[static_cast<std::size_t>(slot)];
    if (!player.grounded) {
        return 0.0f;
    }
    const float speed = glm::length(glm::vec2(player.velocity));
    const float size = kLegSwingMax * std::min(speed / kStrideFullSpeed, 1.0f);
    // Each slot starts at its own tick, so that the players of a team do not march in step.
    const auto start = static_cast<uint64_t>(slot * kStrideTicks / kMaxPlayers);
    const auto step = static_cast<float>((state.tick + start) % uint64_t{kStrideTicks});
    return size * std::sin(glm::two_pi<float>() * step / static_cast<float>(kStrideTicks));
}

PlayerModels playerModels(const WorldState &previous, const WorldState &current, float alpha,
                          int viewSlot) {
    const PlayerBoxes players = playerBoxes(previous, current, alpha, viewSlot);
    PlayerModels result{.count = players.count};
    const bool frozen = current.phase == MatchPhase::MatchEnd; // the tick still counts there
    const auto count = static_cast<std::size_t>(players.count);
    for (std::size_t index = 0; index < count; ++index) {
        const PlayerBox &box = players.boxes[index];
        result.models[index] =
            playerModel(box.slot, current.players[box.slot], box.mins - kPlayerMins,
                        frozen ? 0.0f : legSwing(current, box.slot));
    }
    return result;
}

WeaponView weaponView(const WorldState &current, int viewSlot) {
    const PlayerState &player = current.players[static_cast<std::size_t>(viewSlot)];
    if (!player.active || !player.alive) {
        return {};
    }
    WeaponView view{.count = static_cast<int>(kWeaponBoxes.size())};
    for (std::size_t index = 0; index < kWeaponBoxes.size(); ++index) {
        const BoxSize &box = kWeaponBoxes[index];
        view.parts[index] = {.transform = boxTransform(box.mins, box.maxs), .color = kWeaponColor};
    }
    return view;
}

} // namespace p341
