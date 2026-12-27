#include <doctest/doctest.h>

#include "weapons.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace rounds;
using namespace shots;
using namespace weapons;

namespace {

// The flat surface that the shots of a row meet: `axis` (0 is X, 2 is Z) has the value `value`.
struct Surface {
    int axis;
    float value;
};

// The west wall and the ceiling of the room of `shots::arena()`.
const Surface kWestWall{0, -1024.0f};
const Surface kCeiling{2, 512.0f};

} // namespace

// Criterion R1 (PLAN 8 "Firing" and "Spread"), and the worries "a shot leaves its disc or ignores
// recoilOffset" and "the sampler covers half the disc". Each shot starts from a restored state:
// the place, a full magazine and the recoil of the row. `P` of plan.md is where the ray of yaw' and
// pitch' from the eye meets the surface. A point may lie `kPointTolerance` plus the spread at the
// distance of `P` from it.
TEST_CASE("shot: a shot lands inside its spread disc around the aim with the recoil (table: 4 "
          "rows)") {
    const WeaponRow weapon = baseRow();
    REQUIRE(weapon.spreadStill > 0.0f); // a disc with a size, so that shots can fill it
    const glm::vec3 floorSpot{-512.0f, 0.0f, 24.0f};
    const glm::vec3 airSpot{-512.0f, 0.0f, 174.0f};

    struct Row {
        std::string name;
        bool airborne;
        float pitch;         // of the command. Its yaw is kWallYaw
        RecoilOffset recoil; // (pitch, yaw), restored before each shot
        float aimYaw;        // yaw' and pitch' of plan.md
        float aimPitch;
        Surface surface;
        int shots;
        bool fills; // the shots also fill the disc
    };
    const std::vector<Row> rows = {
        {"at rest", false, 0.0f, {0.0f, 0.0f}, kWallYaw, 0.0f, kWestWall, 200, true},
        {"airborne", true, 0.0f, {0.0f, 0.0f}, kWallYaw, 0.0f, kWestWall, 200, true},
        {"recoilOffset (3, -2)",
         false,
         0.0f,
         {3.0f, -2.0f},
         kWallYaw - 2.0f,
         3.0f,
         kWestWall,
         20,
         false},
        // PLAN 5: the pitch of a shot stops at 89.
        {"pitch 88 with recoilOffset (3, 0)",
         false,
         88.0f,
         {3.0f, 0.0f},
         kWallYaw,
         89.0f,
         kCeiling,
         20,
         false},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        PlayingWorld round;
        World &world = round.world;
        const int axis = row.surface.axis;

        float radius = 0.0f;      // of the disc on the surface. Every shot of a row has the same
        float stillRadius = 0.0f; // the disc of a player at rest at that distance
        float farthest = 0.0f;    // from P
        glm::vec3 low{0.0f};      // the offsets from P to each side, per axis
        glm::vec3 high{0.0f};
        BrokenTicks outside;
        for (int shot = 1; shot <= row.shots; ++shot) {
            place(world, kShooter, row.airborne ? airSpot : floorSpot, !row.airborne);
            readyShot(world, kShooter, row.recoil); // the generator goes on
            advance(world, kShooter, fireAlong(kWallYaw, row.pitch));
            const GameEvent impact = theEvent(world, EventType::Impact);

            const glm::vec3 eye = impact.pos;
            const glm::vec3 forward = viewForward(row.aimYaw, row.aimPitch);
            const glm::vec3 centre =
                eye + forward * ((row.surface.value - eye[axis]) / forward[axis]);
            const float distance = glm::distance(eye, centre);
            radius = currentSpread(world.state(), kShooter) * distance;
            stillRadius = weapon.spreadStill * distance;

            glm::vec3 offset = impact.pos2 - centre;
            const bool isOnSurface = std::abs(offset[axis]) <= kPointTolerance;
            offset[axis] = 0.0f;
            outside.add(shot, !isOnSurface || glm::length(offset) > radius + kPointTolerance);
            farthest = std::max(farthest, glm::length(offset));
            low = glm::min(low, offset);
            high = glm::max(high, offset);
        }
        CAPTURE(radius);
        CAPTURE(farthest);
        CAPTURE(outside.firstTick); // a shot of the row
        CHECK(outside.count == 0);

        if (row.fills) {
            // The largest distance is over half of the radius, and the offsets go over a quarter
            // of it to each side on both axes of the surface.
            CHECK(farthest > radius * 0.5f);
            for (int side = 0; side < 3; ++side) {
                if (side != axis) {
                    CAPTURE(side);
                    CHECK(high[side] > radius * 0.25f);
                    CHECK(low[side] < -radius * 0.25f);
                }
            }
        }
        if (row.airborne) {
            CHECK(farthest > stillRadius); // the disc of a player in the air is the larger one
        }
    }
}

// Criterion R2 (ADR 8 rule 5): one generator, and only a shot draws from it, three numbers.
TEST_CASE("shot: only a shot draws from the generator and it draws three numbers (table: 5 rows)") {
    const WeaponRow weapon = baseRow();

    SUBCASE("a shot tick draws three numbers and the refire wait draws none") {
        PlayingWorld round;
        World &world = round.world;
        const Pcg32 expected = afterDraws(world.state().rng, 3);

        advance(world, kShooter, wallFire());
        REQUIRE(shotCount(world) == 1);
        CHECK(sameRng(world.state().rng, expected));

        for (int tick = 2; tick <= weapon.fireInterval; ++tick) {
            advance(world, kShooter, wallFire());
            REQUIRE(shotCount(world) == 0);
        }
        CHECK(sameRng(world.state().rng, expected));
    }

    SUBCASE("idle ticks draw none") {
        PlayingWorld round;
        World &world = round.world;
        const Pcg32 before = world.state().rng;
        idle(world, weapon.fireInterval);
        CHECK(sameRng(world.state().rng, before));
    }

    SUBCASE("the ticks of a reload draw none") {
        PlayingWorld round;
        World &world = round.world;
        setAmmo(world, kShooter, 0, weapon.reserve);
        const Pcg32 before = world.state().rng;

        advance(world, kShooter, wallFire(kButtonReload));
        REQUIRE(reloadTimerOf(world) == weapon.reloadTicks);
        for (int tick = 2; tick <= weapon.fireInterval; ++tick) {
            advance(world, kShooter, wallFire());
        }
        REQUIRE(reloadTimerOf(world) > 0);
        CHECK(sameRng(world.state().rng, before));
    }

    SUBCASE("the ticks of a freeze draw none") {
        MatchConfig config = neutralMatchConfig();
        config.freezeTicks = kFreeze;
        const MapData map = arena();
        World world;
        loadWorld(world, map, config);
        const Pcg32 before = world.state().rng;

        for (int tick = 1; tick <= kFreeze; ++tick) {
            advance(world, kShooter, wallFire());
            REQUIRE(world.state().phase == MatchPhase::Freeze);
        }
        CHECK(sameRng(world.state().rng, before));
    }

    SUBCASE("two seeds give two end points for the same first shot") {
        const MapData map = arena();
        std::vector<glm::vec3> ends;
        for (const std::uint64_t seed : {std::uint64_t{1}, std::uint64_t{2}}) {
            World world;
            loadWorld(world, map, neutralMatchConfig(), seed);
            enterPlaying(world);
            advance(world, kShooter, wallFire());
            ends.push_back(theEvent(world, EventType::Impact).pos2);
        }
        const std::string first = vec(ends[0]);
        const std::string second = vec(ends[1]);
        CAPTURE(first);
        CAPTURE(second);
        CHECK(ends[0] != ends[1]);
    }
}
