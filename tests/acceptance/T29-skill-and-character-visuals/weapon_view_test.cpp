#include "looks.h"

#include "render/color.h"

#include "acceptance/T08-world-rendering-and-camera/scene.h"
#include "acceptance/T26-characters-and-loadout/loadout.h"
#include "acceptance/T50-weapon-view-models/guns.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

using namespace p341;
using namespace looks;

namespace {

// The box around the model of `gun` in the view. A view looks along -Z, so `mins.z` is the end in
// front.
guns::Bounds viewBounds(const guns::Gun &gun) {
    return guns::boundsOf(guns::pointsOf(gun.model, gun.toView));
}

// Ten players. The viewer has `character` and holds `weaponSlot`.
WorldState holding(std::uint8_t character, std::uint8_t weaponSlot) {
    WorldState state = tenPlayers();
    PlayerState &player = scene::playerOf(state, kViewer);
    player.character = character;
    player.weaponSlot = weaponSlot;
    return state;
}

} // namespace

// Criterion R4: the rules of T14 for each weapon. A tracer starts at the front end of the view.
TEST_CASE("weapon view: every weapon lies at the lower right behind the near plane and ends where "
          "the base weapon ends and no two look the same (table: each weapon at 2 window sizes)") {
    const std::vector<guns::Gun> models = guns::all(); // one for each weapon ID
    const float front = viewBounds(models[kBaseWeapon]).mins.z;
    for (const std::uint8_t weapon : weaponIds()) {
        CAPTURE(int{weapon});
        const guns::Bounds box = viewBounds(models[weapon]);
        CAPTURE(visuals::text(box.mins));
        CAPTURE(visuals::text(box.maxs));
        CHECK(glm::all(glm::lessThan(box.mins, box.maxs)));
        CHECK(box.mins.x > 0.0f);
        CHECK(box.maxs.y < 0.0f);
        CHECK(box.maxs.z < -kNearPlane);
        for (const huds::Size window : {huds::Size{1920, 1080}, huds::Size{1024, 768}}) {
            CAPTURE(huds::text(window));
            const glm::vec4 clip =
                projectionMatrix(kDefaultHorizontalFov, window.width, window.height) *
                glm::vec4((box.mins + box.maxs) * 0.5f, 1.0f);
            CHECK(clip.x / clip.w < 1.0f);
            CHECK(clip.y / clip.w > -1.0f);
        }
        CHECK(scene::isNear(box.mins.z, front, guns::kFrontTolerance));
        for (const std::uint8_t other : weaponIds()) {
            if (other != weapon) {
                CAPTURE(int{other});
                CHECK(models[weapon].look.modelFile != models[other].look.modelFile);
            }
        }
    }
}

// Criterion R4: during a switch the weapon in hand is still the old one.
TEST_CASE("weapon view: it shows the weapon in hand and during a switch the old one (table: each "
          "character with 2 weapon slots)") {
    for (const std::uint8_t character : characterIds()) {
        for (const std::uint8_t hand : loadout::kHands) {
            CAPTURE(nameOfCharacter(character));
            CAPTURE(int{hand});
            const std::uint8_t weapon = loadout::weaponOf(character, hand);
            WorldState state = holding(character, hand);
            // Another player holds the other weapon.
            scene::playerOf(state, kEnemy).character = character;
            scene::playerOf(state, kEnemy).weaponSlot = loadout::otherSlot(hand);
            CHECK(int{weaponInView(state, kViewer)} == int{weapon});

            PlayerState &player = scene::playerOf(state, kViewer);
            player.pendingSlot = loadout::otherSlot(hand);
            player.switchTimer = 1;
            CHECK(int{weaponInView(state, kViewer)} == int{weapon});

            player.alive = false;
            CHECK(int{weaponInView(state, kViewer)} == int{kNone});
        }
    }
    CHECK(int{weaponInView(holding(kNone, kBaseSlot), kViewer)} == int{kBaseWeapon});
}

// Night choice 14: the user does not see its own model, so its tint shows on its weapon. The colour
// of a model is linear, and the mix is made in sRGB (T50).
TEST_CASE("weapon view: a tint of the view slot mixes into its colour (table: each skill)") {
    const WorldState plainState = holding(skills::bolt(), kSignatureSlot);
    REQUIRE(int{weaponInView(plainState, kViewer)} != int{kNone});
    const glm::vec3 grey{0.45f, 0.45f, 0.47f}; // sRGB
    const glm::vec3 base = srgbToLinear(grey);
    CHECK_NEAR(weaponColor(base, scene::playerOf(plainState, kViewer)), base);
    for (const std::uint8_t skill : skillIds()) {
        CAPTURE(int{skill});
        const SkillRow row = skills::skillRow(skill);
        WorldState state = plainState;
        scene::playerOf(state, kViewer).shieldEffect = effectOf(skill, 1);
        const bool isTint = row.effectKind == EffectKind::Tint;
        CHECK_NEAR(weaponColor(base, scene::playerOf(state, kViewer)),
                   isTint ? srgbToLinear(glm::mix(grey, row.colour, kTintShare)) : base);
        // The tint of another player does not count.
        WorldState other = plainState;
        scene::playerOf(other, kEnemy).shieldEffect = effectOf(skill, 1);
        CHECK_NEAR(weaponColor(base, scene::playerOf(other, kViewer)), base);
    }
}
