#include "attachments.h"

#include "render/color.h"
#include "render/models.h"
#include "sim/skill.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

using namespace p341;

namespace {

ModelMaterial materialOf(std::string_view name) {
    ModelMaterial material;
    material.name = std::string(name);
    material.baseColor = {0.06f, 0.3f, 0.07f};
    return material;
}

// The first skill that colours its target.
std::uint8_t tintSkill() {
    for (std::size_t skill = 0; skill < skillTable().size(); ++skill) {
        if (skillTable()[skill].effectKind == EffectKind::Tint) {
            return static_cast<std::uint8_t>(skill);
        }
    }
    FAIL("no skill tints");
    return kNone;
}

} // namespace

// Criterion R3 (PLAN 10, "Models" and "Light"), and the worry "an accent colour that is converted
// to linear light twice".
TEST_CASE("look colour: the accent material has the accent colour in linear light and any other "
          "material the colour of the body (table: 10 slots with and without a tint)") {
    // The transfer function of sRGB: 0.5 gives 0.2140 and 0.8 gives 0.6038.
    const glm::vec3 accent{0.5f, 0.8f, 1.0f};
    const glm::vec3 linear{0.2140f, 0.6038f, 1.0f};
    const std::uint8_t skill = tintSkill();
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        CAPTURE(slot);
        PlayerState player;
        CHECK_NEAR(lookColor(materialOf("accent"), accent, slot, player), linear);
        for (const bool isTinted : {false, true}) {
            CAPTURE(isTinted);
            if (isTinted) {
                player.shieldEffect.ticksLeft = 1;
                player.shieldEffect.skill = skill;
                const glm::vec3 mixed = glm::mix(accent, skillTable()[skill].colour, kTintShare);
                const glm::vec3 shown = lookColor(materialOf("accent"), accent, slot, player);
                CHECK_NEAR(shown, srgbToLinear(mixed));
                CHECK_FALSE(scene::isNear(shown, linear));
            }
            for (const std::string_view name : {"team", "Accent", "Black", ""}) {
                CAPTURE(name);
                CHECK_NEAR(lookColor(materialOf(name), accent, slot, player),
                           bodyColor(materialOf(name), slot, player));
            }
        }
    }
}
