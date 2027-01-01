#include "bodies.h"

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

ModelMaterial materialOf(std::string_view name, glm::vec3 baseColor) {
    ModelMaterial material;
    material.name = std::string(name);
    material.baseColor = baseColor;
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

// Criterion R13 (PLAN 10, "Models" and the team colours), and the worry "a player in the wrong
// team colour".
TEST_CASE("body colour: the team material has the team colour times its brightness and any other "
          "material its own colour (table: 10 slots with and without a tint)") {
    CHECK_NEAR(brightness({1.0f, 1.0f, 1.0f}), 1.0f);
    CHECK_NEAR(brightness({1.0f, 0.0f, 0.0f}), 0.2126f);
    CHECK_NEAR(brightness({0.0f, 1.0f, 0.0f}), 0.7152f);
    CHECK_NEAR(brightness({0.0f, 0.0f, 1.0f}), 0.0722f);

    const std::uint8_t skill = tintSkill();
    const glm::vec3 skillColour = skillTable()[skill].colour;
    const glm::vec3 own{0.06f, 0.3f, 0.07f};
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        CAPTURE(slot);
        // PLAN 10: team A is slots 0 to 4 and blue, team B is orange. Both are sRGB colours.
        const glm::vec3 team =
            slot < kMaxTeamSize ? glm::vec3(0.25f, 0.55f, 1.0f) : glm::vec3(1.0f, 0.45f, 0.15f);
        PlayerState player;
        for (const bool isTinted : {false, true}) {
            CAPTURE(isTinted);
            if (isTinted) {
                player.shieldEffect.ticksLeft = 1;
                player.shieldEffect.skill = skill;
            }
            const glm::vec3 shown =
                srgbToLinear(isTinted ? glm::mix(team, skillColour, kTintShare) : team);
            CHECK_NEAR(bodyColor(materialOf(kTeamMaterial, glm::vec3(1.0f)), slot, player), shown);
            CHECK_NEAR(bodyColor(materialOf(kTeamMaterial, glm::vec3(0.5f)), slot, player),
                       shown * 0.5f);
            CHECK_NEAR(bodyColor(materialOf(kTeamMaterial, {0.0f, 0.5f, 0.0f}), slot, player),
                       shown * 0.3576f);

            for (const std::string_view name : {"accent", "Team", ""}) {
                CAPTURE(name);
                const glm::vec3 colour = bodyColor(materialOf(name, own), slot, player);
                CHECK_NEAR(colour, isTinted ? weaponColor(own, player) : own);
                CHECK(scene::isNear(colour, own) != isTinted);
            }
        }
    }
}
