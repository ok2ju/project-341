#include "looks.h"

#include "acceptance/T08-world-rendering-and-camera/scene.h"
#include "acceptance/T26-characters-and-loadout/loadout.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

using namespace p341;
using namespace looks;

namespace {

// The Z of the end in front. A view looks along -Z.
float frontOf(const WeaponRow &row) {
    float front = std::numeric_limits<float>::max();
    for (const ModelBox &box : row.viewBoxes) {
        front = std::min(front, box.mins.z);
    }
    return front;
}

// Ten players. The viewer has `character` and holds `weaponSlot`.
WorldState holding(std::uint8_t character, std::uint8_t weaponSlot) {
    WorldState state = tenPlayers();
    PlayerState &player = scene::playerOf(state, kViewer);
    player.character = character;
    player.weaponSlot = weaponSlot;
    return state;
}

// "" when the view shows the boxes of `weapon` and no other.
std::string viewErrors(const WeaponView &view, std::uint8_t weapon) {
    const WeaponRow row = loadout::rowOf(weapon);
    if (row.viewBoxes.empty()) {
        return "the row has no box";
    }
    std::vector<visuals::Corners> expected;
    for (const ModelBox &box : row.viewBoxes) {
        expected.push_back(visuals::boxCorners(box.mins, box.maxs));
    }
    return boxErrors(view.parts, view.count, expected);
}

} // namespace

// Criterion R4: the rules of T14 for each weapon. A tracer starts at the front end of the view.
TEST_CASE("weapon view: every weapon lies at the lower right behind the near plane and ends where "
          "the base weapon ends and no two look the same (table: each weapon at 2 window sizes)") {
    const float front = frontOf(shots::baseRow());
    for (const std::uint8_t weapon : weaponIds()) {
        CAPTURE(int{weapon});
        const WeaponRow row = loadout::rowOf(weapon);
        CHECK(row.viewBoxes.size() >= 1U);
        CHECK(row.viewBoxes.size() <= static_cast<std::size_t>(kMaxWeaponViewParts));
        for (const ModelBox &box : row.viewBoxes) {
            CAPTURE(looks::text(box));
            CHECK(isBox(box));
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
        }
        CHECK(scene::isNear(frontOf(row), front));
        for (const std::uint8_t other : weaponIds()) {
            if (other != weapon) {
                CAPTURE(int{other});
                CHECK_FALSE(sameBoxes(row.viewBoxes, loadout::rowOf(other).viewBoxes));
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
            CHECK(viewErrors(weaponView(state, kViewer), weapon) == "");

            PlayerState &player = scene::playerOf(state, kViewer);
            player.pendingSlot = loadout::otherSlot(hand);
            player.switchTimer = 1;
            CHECK(viewErrors(weaponView(state, kViewer), weapon) == "");

            player.alive = false;
            CHECK(weaponView(state, kViewer).count == 0);
        }
    }
    CHECK(viewErrors(weaponView(holding(kNone, kBaseSlot), kViewer), kBaseWeapon) == "");
}

// Night choice 14: the user does not see its own model, so its tint shows on its weapon.
TEST_CASE("weapon view: a tint of the view slot mixes into its colour (table: each skill)") {
    const WorldState plainState = holding(skills::bolt(), kSignatureSlot);
    const WeaponView plain = weaponView(plainState, kViewer);
    REQUIRE(plain.count >= 1);
    for (const std::uint8_t skill : skillIds()) {
        CAPTURE(int{skill});
        const SkillRow row = skills::skillRow(skill);
        WorldState state = plainState;
        scene::playerOf(state, kViewer).shieldEffect = effectOf(skill, 1);
        const WeaponView view = weaponView(state, kViewer);
        REQUIRE(view.count == plain.count);
        // The tint of another player does not count.
        WorldState other = plainState;
        scene::playerOf(other, kEnemy).shieldEffect = effectOf(skill, 1);
        const WeaponView untouched = weaponView(other, kViewer);
        REQUIRE(untouched.count == plain.count);
        for (int i = 0; i < plain.count; ++i) {
            const auto index = static_cast<std::size_t>(i);
            const glm::vec3 grey = plain.parts[index].color;
            const bool isTint = row.effectKind == EffectKind::Tint;
            CHECK_NEAR(view.parts[index].color,
                       isTint ? glm::mix(grey, row.colour, kTintShare) : grey);
            CHECK_NEAR(untouched.parts[index].color, grey);
        }
    }
}
