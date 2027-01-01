#include "guns.h"

#include "sim/character.h"

#include "acceptance/T26-characters-and-loadout/loadout.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;

// Criterion A1, and the worry "a weapon ID that shows the gun of another weapon".
TEST_CASE("weapon looks: every weapon has its own model with a muzzle and a grip (table: the gun "
          "of each character)") {
    const std::vector<guns::Gun> all = guns::all(); // checks the muzzle and the number of rows

    for (std::size_t weapon = 0; weapon < all.size(); ++weapon) {
        CAPTURE(weapon);
        CHECK(findNode(all[weapon].model, "grip") != nullptr);
        CHECK(findNode(all[weapon].model, "no such node") == nullptr);
        for (std::size_t other = 0; other < weapon; ++other) {
            CAPTURE(other);
            CHECK(all[weapon].look.modelFile != all[other].look.modelFile);
            const bool sameShape =
                guns::pointsOf(all[weapon].model) == guns::pointsOf(all[other].model);
            CHECK_FALSE(sameShape);
        }
    }

    // Table 2 of T46, an owner answer: the signature weapon of each character and its model.
    struct Row {
        std::string_view character;
        std::string_view modelFile;
    };
    const std::vector<Row> rows = {
        {"Bolt", "weapon_scatter_gun.glb"}, {"Mast", "weapon_long_rifle.glb"},
        {"Kite", "weapon_rail.glb"},        {"Wren", "weapon_launcher.glb"},
        {"Flint", "weapon_lobber.glb"},     {"Moss", "weapon_lance.glb"},
        {"Pike", "weapon_coil_gun.glb"},    {"Dune", "weapon_stinger.glb"},
        {"Rook", "weapon_hand_cannon.glb"}, {"Vale", "weapon_dart_gun.glb"},
        {"Ember", "weapon_choke_gun.glb"},  {"Quill", "weapon_thumper.glb"},
    };
    CHECK(all[kBaseWeapon].look.modelFile == "weapon_base.glb");
    for (const Row &row : rows) {
        CAPTURE(row.character);
        const std::uint8_t weapon = loadout::weaponOf(loadout::idOf(row.character), kSignatureSlot);
        REQUIRE(std::size_t{weapon} < all.size());
        CHECK(all[weapon].look.modelFile == row.modelFile);
    }
}

// Criterion A2, and the worry "a muzzle that is not where the tracer starts". The test of the
// tracer compares the same point with the effects.
TEST_CASE("weapon view: the muzzle of every weapon is on the muzzle point") {
    for (const guns::Gun &gun : guns::all()) {
        CAPTURE(gun.look.modelFile);
        CHECK_NEAR(guns::moved(gun.toView, guns::placeOf(gun.model, "muzzle")), kMuzzlePoint);
    }
}

// Criterion A3, and the worry "covers the crosshair".
TEST_CASE("weapon view: no vertex is left of the screen centre or above it or in front of the near "
          "plane (table: each weapon at 2 window sizes)") {
    for (const guns::Gun &gun : guns::all()) {
        CAPTURE(gun.look.modelFile);
        int tooNear = 0;
        int left = 0;
        int above = 0;
        for (const glm::vec3 point : guns::pointsOf(gun.model, gun.toView)) {
            if (point.z >= -kNearPlane) {
                ++tooNear; // it has no place on the screen
                continue;
            }
            for (const guns::Window window : guns::kWindows) {
                const glm::vec2 place = guns::onScreen(point, window);
                left += place.x < 0.0f ? 1 : 0;
                above += place.y > 0.0f ? 1 : 0;
            }
        }
        CHECK(tooNear == 0);
        CHECK(left == 0);
        CHECK(above == 0);
    }
}

// Criterion R1, and the worries "mirrored", "upside down" and "points at the player". A model has
// its barrel along +X, its left side along +Y and its top along +Z.
TEST_CASE("weapon view: every gun points forward and stands upright and is not mirrored") {
    for (const guns::Gun &gun : guns::all()) {
        CAPTURE(gun.look.modelFile);
        const float scale = gun.look.viewScale;
        CHECK(scale > 0.0f);
        const glm::mat3 axes(gun.toView);
        CHECK_NEAR(axes[0], glm::vec3(0.0f, 0.0f, -scale)); // the barrel goes away from the eye
        CHECK_NEAR(axes[1], glm::vec3(-scale, 0.0f, 0.0f)); // the left side stays on the left
        CHECK_NEAR(axes[2], glm::vec3(0.0f, scale, 0.0f));  // the top stays up

        // The file itself has the axes that the transform expects: the handle of every gun is
        // below its barrel and nearer to the eye.
        const glm::vec3 grip = guns::moved(gun.toView, guns::placeOf(gun.model, "grip"));
        CHECK(grip.y < kMuzzlePoint.y);
        CHECK(grip.z > kMuzzlePoint.z);
    }
}

// Criterion R2 (decision 511): the gun itself ends at the muzzle point, not only its node.
TEST_CASE("weapon view: the front end of every gun is at the muzzle point and its middle is on the "
          "screen (table: each weapon at 2 window sizes)") {
    for (const guns::Gun &gun : guns::all()) {
        CAPTURE(gun.look.modelFile);
        const guns::Bounds bounds = guns::boundsOf(guns::pointsOf(gun.model, gun.toView));
        CAPTURE(bounds.mins.z);
        CHECK(scene::isNear(bounds.mins.z, kMuzzlePoint.z, guns::kFrontTolerance));
        // The muzzle is not beside the gun.
        CHECK(bounds.mins.x < kMuzzlePoint.x);
        CHECK(bounds.maxs.x > kMuzzlePoint.x);
        CHECK(bounds.mins.y < kMuzzlePoint.y);
        CHECK(bounds.maxs.y > kMuzzlePoint.y);

        const glm::vec3 centre = (bounds.mins + bounds.maxs) * 0.5f;
        for (const guns::Window window : guns::kWindows) {
            CAPTURE(window.width);
            const glm::vec2 place = guns::onScreen(centre, window);
            CHECK(place.x < 1.0f);
            CHECK(place.y > -1.0f);
        }
    }
}
