#include <doctest/doctest.h>

#include "huds.h"

#include <glm/glm.hpp>

#include <cmath>
#include <optional>
#include <string>
#include <vector>

using namespace p341;
using namespace huds;

namespace {

bool isNearPixel(float value, float expected) {
    return std::abs(value - expected) <= kPixelTolerance;
}

// Where a point `distance` ahead of the camera and `spread × distance` to its right lands, in
// pixels right of `C`. Camera space is +X right and -Z forward.
float projectedGap(float spread, float horizontalFov, Size size) {
    const float distance = 100.0f;
    const glm::vec4 clip = projectionMatrix(horizontalFov, size.width, size.height) *
                           glm::vec4(spread * distance, 0.0f, -distance, 1.0f);
    return clip.x / clip.w * centreOf(size).x;
}

} // namespace

// Criterion A2, the function (PLAN 8, choice 3 of plan.md), and the worry "the crosshair gap uses
// the 16:9 angle on a wide window". 3440 x 1440 is the wide row: there the 16:9 formula is wrong
// and only the projected point decides.
TEST_CASE("crosshair: crosshairGap is the radius of the spread disc on screen (table: 4 spreads "
          "and 4 sizes and 3 fields of view)") {
    const WeaponRow row = shots::baseRow();
    const std::vector<float> spreads = {0.0f, row.spreadStill, row.spreadStill + row.spreadMove,
                                        row.spreadStill + row.spreadMove + row.spreadAir};
    int rowsAt16To9 = 0;

    for (const float spread : spreads) {
        for (const Size size : kSizes) {
            for (const float fov : {80.0f, 100.0f, 130.0f}) {
                CAPTURE(spread);
                const std::string window = text(size);
                CAPTURE(window);
                CAPTURE(fov);

                const float gap = crosshairGap(spread, fov, size.width, size.height);

                const float projected = projectedGap(spread, fov, size);
                CHECK_MESSAGE(isNearPixel(gap, projected),
                              gap << " is not the projected point at " << projected);
                if (size.width * 9 == size.height * 16) {
                    ++rowsAt16To9;
                    const float formula =
                        spread * centreOf(size).x / std::tan(glm::radians(fov) / 2.0f);
                    CHECK_MESSAGE(isNearPixel(gap, formula),
                                  gap << " is not spread x (width / 2) / tan(fov / 2) = "
                                      << formula);
                }
            }
        }
    }
    CHECK(rowsAt16To9 == 4 * 3 * 3);
}

// Criterion A2, the source (ADR 10 rule 3, decision 132), and the worries "the gap uses a copy of
// the spread formula" and "the gap does not change when the player runs or jumps". The view slot
// stands, runs, jumps, lands and crouches. After every tick the four inner edges are compared with
// `currentSpread` of that state, at the four sizes.
TEST_CASE("crosshair: the gap follows currentSpread while the view slot stands and runs and "
          "jumps and crouches") {
    weapons::PlayingWorld round;
    World &world = round.world;
    const int slot = shots::kShooter;

    players::BrokenTicks broken;
    std::string firstBroken;
    int ticks = 0;
    const auto step = [&](const UserCmd &cmd) {
        players::advance(world, slot, cmd);
        ++ticks;
        const float spread = currentSpread(world.state(), slot);
        for (const Size size : kSizes) {
            const float expected =
                crosshairGap(spread, kDefaultHorizontalFov, size.width, size.height);
            const std::optional<CrosshairGaps> gaps =
                crosshairGaps(layoutOf(world.state(), world.config(), slot, size), size);
            const bool isBroken = !hasGap(gaps, expected);
            if (isBroken && broken.count == 0) {
                firstBroken = text(size) + ": " + text(gaps) + ", expected " +
                              movement::num(expected) + " for the spread " + movement::num(spread);
            }
            broken.add(ticks, isBroken);
        }
    };
    // The gap right of `C` at 1920 x 1080, or -1 with no crosshair.
    const auto gapNow = [&]() {
        const std::optional<CrosshairGaps> gaps =
            crosshairGaps(layoutOf(world.state(), world.config(), slot, kDesignSize), kDesignSize);
        return gaps ? gaps->right : -1.0f;
    };
    const auto viewer = [&]() -> const PlayerState & { return players::playerOf(world, slot); };

    for (int i = 0; i < 10; ++i) {
        step(UserCmd{});
    }
    REQUIRE(viewer().grounded);
    REQUIRE(scene::horizontal(viewer().velocity) == 0.0f);
    const float standingSpread = currentSpread(world.state(), slot);
    const float standing = gapNow();

    for (int i = 0; i < 200; ++i) {
        step(players::forwardCmd());
    }
    REQUIRE(viewer().grounded);
    REQUIRE(scene::horizontal(viewer().velocity) > kSpreadSpeedMin);
    REQUIRE(currentSpread(world.state(), slot) > standingSpread);
    const float running = gapNow();

    step(players::forwardCmd(0.0f, kButtonJump));
    for (int i = 0; i < 10; ++i) {
        step(players::forwardCmd());
    }
    REQUIRE_FALSE(viewer().grounded);
    REQUIRE(currentSpread(world.state(), slot) > standingSpread);
    const float inAir = gapNow();

    for (int i = 0; i < 250; ++i) {
        step(UserCmd{});
    }
    REQUIRE(viewer().grounded);
    REQUIRE(scene::horizontal(viewer().velocity) == 0.0f);

    for (int i = 0; i < 30; ++i) {
        step(players::buttonCmd(kButtonCrouch));
    }
    REQUIRE(viewer().grounded);
    REQUIRE(viewer().crouched);

    CAPTURE(broken.firstTick);
    CAPTURE(firstBroken);
    CHECK(broken.count == 0);
    CHECK(standing >= 0.0f);
    CHECK(running > standing);
    CHECK(inAir > standing);
}

// Criterion A2, the view slot (ADR 10 rule 4), and the worry "the gap uses the spread of slot 0
// for another view slot". Slot 5 is in the air at speed and slot 0 stands, so their spreads
// differ. The field of view of the view counts too.
TEST_CASE("crosshair: the gap follows the spread of the view slot and the field of view of the "
          "view") {
    weapons::PlayingWorld round;
    WorldState state = round.world.state();
    PlayerState &moving = scene::playerOf(state, shots::kTarget);
    moving.grounded = false;
    moving.velocity = {kSpreadSpeedMax, 0.0f, 0.0f};
    moving.origin.z += 64.0f;
    REQUIRE(currentSpread(state, shots::kTarget) > currentSpread(state, shots::kShooter));

    for (const int viewSlot : {shots::kShooter, shots::kTarget}) {
        for (const Size size : kSizes) {
            for (const float fov : {80.0f, kDefaultHorizontalFov}) {
                CAPTURE(viewSlot);
                const std::string window = text(size);
                CAPTURE(window);
                CAPTURE(fov);
                const float expected =
                    crosshairGap(currentSpread(state, viewSlot), fov, size.width, size.height);

                const std::optional<CrosshairGaps> gaps = crosshairGaps(
                    layoutOf(state, round.world.config(), viewSlot, size, {}, fov), size);

                CHECK_MESSAGE(hasGap(gaps, expected), text(gaps) << ", expected " << expected);
            }
        }
    }
}
