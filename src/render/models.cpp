#include "render/models.h"

#include "render/body.h"
#include "render/camera.h"
#include "render/color.h"
#include "sim/skill.h"
#include "sim/trace.h"
#include "sim/weapon.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cstddef>
#include <span>

namespace p341 {

namespace {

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

} // namespace

glm::vec3 playerColor(int slot, const PlayerState &player) {
    return withTint(teamColor(teamOf(slot)), player);
}

PlayerModels playerModels(const WorldState &previous, const WorldState &current, float alpha,
                          int viewSlot) {
    constexpr glm::vec3 kUpAxis{0.0f, 0.0f, 1.0f};
    const PlayerBoxes players = playerBoxes(previous, current, alpha, viewSlot);
    PlayerModels result{.count = players.count};
    const auto count = static_cast<std::size_t>(players.count);
    for (std::size_t index = 0; index < count; ++index) {
        const PlayerBox &box = players.boxes[index];
        const PlayerState &player = current.players[box.slot];
        const glm::mat4 place = glm::translate(glm::mat4(1.0f), box.mins - kPlayerMins);
        result.models[index] = {
            .slot = box.slot,
            .transform = glm::rotate(place, glm::radians(player.yaw), kUpAxis),
            .color = playerColor(box.slot, player),
        };
    }
    return result;
}

uint8_t weaponInView(const WorldState &current, int viewSlot) {
    const PlayerState &player = current.players[static_cast<std::size_t>(viewSlot)];
    if (!player.active || !player.alive) {
        return kNone;
    }
    return weaponInSlot(player, player.weaponSlot);
}

glm::vec3 weaponColor(glm::vec3 baseColor, const PlayerState &player) {
    const glm::vec3 shown{linearToSrgb(baseColor.r), linearToSrgb(baseColor.g),
                          linearToSrgb(baseColor.b)};
    return srgbToLinear(withTint(shown, player));
}

glm::vec3 bodyColor(const ModelMaterial &material, int slot, const PlayerState &player) {
    if (material.name == kTeamMaterial) {
        return srgbToLinear(playerColor(slot, player)) * brightness(material.baseColor);
    }
    return weaponColor(material.baseColor, player);
}

glm::vec3 lookColor(const ModelMaterial &material, glm::vec3 accent, int slot,
                    const PlayerState &player) {
    if (material.name == kAccentMaterial) {
        return weaponColor(srgbToLinear(accent), player);
    }
    return bodyColor(material, slot, player);
}

} // namespace p341
