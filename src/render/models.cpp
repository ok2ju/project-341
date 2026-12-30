#include "render/models.h"

#include "render/camera.h"
#include "sim/character.h"
#include "sim/skill.h"
#include "sim/trace.h"
#include "sim/weapon.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>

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

constexpr glm::vec3 kWeaponColor{0.45f, 0.45f, 0.47f};

// Moves the box from (0, 0, 0) to (1, 1, 1) to the box from `mins` to `maxs`.
glm::mat4 boxTransform(glm::vec3 mins, glm::vec3 maxs) {
    return glm::scale(glm::translate(glm::mat4(1.0f), mins), maxs - mins);
}

glm::mat4 turn(float degrees, glm::vec3 axis) {
    return glm::rotate(glm::mat4(1.0f), glm::radians(degrees), axis);
}

// `color` mixed with the colour of the first running effect of `player` that has the kind Tint. The
// slow of a trigger comes last and tints with any kind: its skill shows the area and not the
// victim.
glm::vec3 withTint(glm::vec3 color, const PlayerState &player) {
    const std::span<const SkillRow> skills = skillTable();
    for (const TimedEffect &effect : {
             player.gravityEffect,
             player.shieldEffect,
             player.healEffect,
             player.reductionEffect,
             player.speedEffect,
             player.airEffect,
         }) {
        if (effect.ticksLeft > 0 && effect.skill < skills.size() &&
            skills[effect.skill].effectKind == EffectKind::Tint) {
            return glm::mix(color, skills[effect.skill].colour, kTintShare);
        }
    }
    if (player.slowEffect.ticksLeft > 0 && player.slowEffect.skill < skills.size()) {
        return glm::mix(color, skills[player.slowEffect.skill].colour, kTintShare);
    }
    return color;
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
    const glm::mat4 torso = body * turn(-swing * kTorsoTwist, kUpAxis);
    model.parts[kPartTorso].transform =
        torso * boxTransform({-kTorsoHalfDepth, -kTorsoHalfWidth, split},
                             {kTorsoHalfDepth, kTorsoHalfWidth, volumes.headMins.z});
    model.parts[kPartLeftLeg].transform =
        hip * turn(swing, kLeftAxis) *
        boxTransform({-kLegHalfDepth, kLegInnerSide, feet - split},
                     {kLegHalfDepth, kLegOuterSide, 0.0f});
    model.parts[kPartRightLeg].transform =
        hip * turn(-swing, kLeftAxis) *
        boxTransform({-kLegHalfDepth, -kLegOuterSide, feet - split},
                     {kLegHalfDepth, -kLegInnerSide, 0.0f});
    const glm::vec3 color = playerColor(slot, player);
    for (BoxPart &part : model.parts) {
        part.color = color;
    }

    const std::span<const CharacterRow> characters = characterTable();
    if (player.character < characters.size()) {
        // Crouch lowers the details as far as the leg split.
        const glm::mat4 lowered = glm::translate(torso, kUpAxis * (split - kLegSplitZ));
        for (const ModelBox &box : characters[player.character].model) {
            model.details[static_cast<std::size_t>(model.detailCount)] = {
                .transform = lowered * boxTransform(box.mins, box.maxs),
                .color = color * kDetailShade,
            };
            ++model.detailCount;
        }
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

glm::vec3 playerColor(int slot, const PlayerState &player) {
    return withTint(teamColor(teamOf(slot)), player);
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
    const glm::vec3 color = withTint(kWeaponColor, player);
    WeaponView view;
    for (const ModelBox &box : weaponTable()[weaponInSlot(player, player.weaponSlot)].viewBoxes) {
        view.parts[static_cast<std::size_t>(view.count)] = {
            .transform = boxTransform(box.mins, box.maxs),
            .color = color,
        };
        ++view.count;
    }
    return view;
}

} // namespace p341
