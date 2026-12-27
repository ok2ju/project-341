#include <doctest/doctest.h>

#include "weapons.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace rounds;
using namespace shots;
using namespace weapons;

// Criterion A1, and the worries "the spread penalty starts under 80 or grows above 320", "vertical
// speed counts as speed" and "the crouch factor applies in the air". No tick runs: each row is a
// restored player, and `currentSpread` reads it.
TEST_CASE("spread: currentSpread follows the formula of PLAN 8 (table: 12 rows)") {
    const WeaponRow weapon = baseRow();
    const float still = weapon.spreadStill;
    const float move = weapon.spreadMove;
    const float air = weapon.spreadAir;
    const float crouch = kCrouchSpreadFactor;

    struct Row {
        std::string name;
        glm::vec3 velocity;
        bool grounded;
        bool crouched;
        float expected;
    };
    const std::vector<Row> rows = {
        {"grounded, speed 0", {0.0f, 0.0f, 0.0f}, true, false, still},
        {"grounded, speed 80", {80.0f, 0.0f, 0.0f}, true, false, still},
        {"grounded, speed 200", {200.0f, 0.0f, 0.0f}, true, false, still + move * 0.5f},
        {"grounded, speed 320", {320.0f, 0.0f, 0.0f}, true, false, still + move},
        {"grounded, speed 500", {500.0f, 0.0f, 0.0f}, true, false, still + move},
        {"grounded, velocity (192, 256, 0)", {192.0f, 256.0f, 0.0f}, true, false, still + move},
        {"airborne, speed 0", {0.0f, 0.0f, 0.0f}, false, false, still + air},
        {"airborne, speed 320", {320.0f, 0.0f, 0.0f}, false, false, still + move + air},
        {"airborne, velocity (0, 0, 300)", {0.0f, 0.0f, 300.0f}, false, false, still + air},
        {"crouched, grounded, speed 0", {0.0f, 0.0f, 0.0f}, true, true, still * crouch},
        {"crouched, grounded, speed 320",
         {320.0f, 0.0f, 0.0f},
         true,
         true,
         (still + move) * crouch},
        {"crouched, airborne, speed 0", {0.0f, 0.0f, 0.0f}, false, true, still + air},
    };

    const MapData map = arena();
    World world;
    loadWorld(world, map, neutralMatchConfig());
    for (const Row &row : rows) {
        CAPTURE(row.name);
        WorldState state = world.state();
        PlayerState &shooter = state.players[static_cast<std::size_t>(kShooter)];
        shooter.velocity = row.velocity;
        shooter.grounded = row.grounded;
        shooter.crouched = row.crouched;
        // Slot 5 stands at rest in every row.
        PlayerState &other = state.players[static_cast<std::size_t>(kTarget)];
        other.velocity = glm::vec3(0.0f);
        other.grounded = true;
        other.crouched = false;
        world.restoreState(state);

        const float spread = currentSpread(world.state(), kShooter);
        CAPTURE(spread);
        CAPTURE(row.expected);
        CHECK(isNear(spread, row.expected, kSpreadTolerance));

        // The function reads the player of its slot only.
        const float spreadOfOther = currentSpread(world.state(), kTarget);
        CAPTURE(spreadOfOther);
        CHECK(isNear(spreadOfOther, still, kSpreadTolerance));
    }
}

// Criterion A2 (ADR 13), and the worries "the sampler forgets the square root" and "covers half
// the disc". Without the square root the mean length is half of the radius. The shares of the four
// quarters are an addition to plan.md.
TEST_CASE(
    "spread: 10000 seeded offsets fill the disc evenly with two draws each (table: 2 seeds)") {
    const float radius = baseRow().spreadStill * kShotRange;
    REQUIRE(radius > 0.0f);
    const int count = 10'000;
    // The length of a point on the edge may round a few float steps above the radius.
    const float edge = radius * 1.00001f;

    for (const std::uint64_t seed : {std::uint64_t{1}, std::uint64_t{2}}) {
        CAPTURE(seed);
        Pcg32 rng = pcg32Seed(seed, 0);
        const Pcg32 start = rng;

        float longest = 0.0f;
        double lengthSum = 0.0;
        double xSum = 0.0;
        double ySum = 0.0;
        std::array<int, 4> quarters{}; // by the signs of x and y
        for (int i = 0; i < count; ++i) {
            const glm::vec2 offset = spreadOffset(rng, radius);
            const float length = glm::length(offset);
            longest = std::max(longest, length);
            lengthSum += static_cast<double>(length);
            xSum += static_cast<double>(offset.x);
            ySum += static_cast<double>(offset.y);
            const std::size_t quarter = (offset.x < 0.0f ? 1U : 0U) + (offset.y < 0.0f ? 2U : 0U);
            ++quarters[quarter];
        }
        const double meanLength = lengthSum / count;
        const double meanX = xSum / count;
        const double meanY = ySum / count;
        const double meanOfDisc = static_cast<double>(radius) * 2.0 / 3.0;
        const int fewest = *std::ranges::min_element(quarters);
        const int most = *std::ranges::max_element(quarters);
        CAPTURE(radius);
        CAPTURE(longest);
        CAPTURE(meanLength);
        CAPTURE(meanX);
        CAPTURE(meanY);
        CAPTURE(fewest);
        CAPTURE(most);

        CHECK(longest <= edge);
        CHECK(std::abs(meanLength - meanOfDisc) <= 0.02 * meanOfDisc);
        CHECK(std::abs(meanX) <= 0.02 * static_cast<double>(radius));
        CHECK(std::abs(meanY) <= 0.02 * static_cast<double>(radius));
        // A quarter of the disc holds a quarter of the offsets, 25 % ± 2 %.
        CHECK(fewest >= count * 23 / 100);
        CHECK(most <= count * 27 / 100);
        // An offset draws exactly two numbers.
        CHECK(sameRng(rng, afterDraws(start, 2 * count)));
    }

    Pcg32 rng = pcg32Seed(1, 0);
    const glm::vec2 none = spreadOffset(rng, 0.0f);
    CHECK(none.x == 0.0f);
    CHECK(none.y == 0.0f);
}

// Criterion R3 (decision 254, PLAN 8): the columns that T13 reads have usable values. Every value
// is [tune], so no number of the row stands here.
TEST_CASE("spread: the base row has usable values for the magazine and the spread and the recoil") {
    const WeaponRow row = baseRow();
    CHECK(row.magazine > 0);
    CHECK(row.reloadTicks > 0);
    CHECK(row.reserve == kInfiniteReserve);
    CHECK(row.spreadStill >= 0.0f);
    CHECK(row.spreadMove > 0.0f);
    CHECK(row.spreadAir > 0.0f);
    CHECK(row.recoilPitch > 0.0f);
    CHECK(row.recoilYaw >= 0.0f);
    CHECK(row.recoilMax > 0.0f);
    CHECK(row.recoilRecover > 0.0f);
}
