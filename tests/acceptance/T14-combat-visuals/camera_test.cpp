#include <doctest/doctest.h>

#include "visuals.h"

#include <glm/glm.hpp>

#include <cmath>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace shots;
using namespace weapons;
using namespace visuals;

// Criterion R1 (PLAN 8 "Recoil", ADR 7), and the worry "the camera ignores recoilOffset or blends
// it or passes 89 degrees of pitch". `recoilOffset` is (pitch, yaw), as in `RecoilOffset`.
TEST_CASE("camera: the view is the view angles plus recoilOffset of the current state (table: 6 "
          "rows)") {
    const float yaw = 30.0f;
    const float pitch = 10.0f;

    struct Row {
        std::string name;
        float pitch;           // the argument. The yaw argument is `yaw`
        RecoilOffset previous; // of the view slot
        RecoilOffset current;  // of the view slot
        RecoilOffset other;    // of slot 5, in both states
        float alpha;
        float expectedYaw;
        float expectedPitch;
    };
    const std::vector<Row> rows = {
        {"recoilOffset (0, 0)", pitch, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}, 1.0f, yaw, pitch},
        {"current (3, -2) and previous (1, 1) at alpha 0.25: no blending",
         pitch,
         {1.0f, 1.0f},
         {3.0f, -2.0f},
         {0.0f, 0.0f},
         0.25f,
         yaw - 2.0f,
         pitch + 3.0f},
        {"pitch 88 with current (3, 0)",
         88.0f,
         {0.0f, 0.0f},
         {3.0f, 0.0f},
         {0.0f, 0.0f},
         1.0f,
         yaw,
         89.0f},
        {"pitch -88 with current (-3, 0)",
         -88.0f,
         {0.0f, 0.0f},
         {-3.0f, 0.0f},
         {0.0f, 0.0f},
         1.0f,
         yaw,
         -89.0f},
        {"recoilOffset (4, 4) of another slot",
         pitch,
         {0.0f, 0.0f},
         {0.0f, 0.0f},
         {4.0f, 4.0f},
         1.0f,
         yaw,
         pitch},
    };

    {
        const MapData map = movement::flatMap();
        World world;
        loadWorld(world, map, neutralMatchConfig());
        const WorldState spawned = world.state();
        const auto withRecoil = [&](RecoilOffset viewer, RecoilOffset other) {
            return scene::stateWith(world, spawned, [&](WorldState &state) {
                scene::playerOf(state, kShooter).recoilOffset = viewer;
                scene::playerOf(state, kTarget).recoilOffset = other;
            });
        };
        for (const Row &row : rows) {
            CAPTURE(row.name);
            const WorldState previous = withRecoil(row.previous, row.other);
            const WorldState current = withRecoil(row.current, row.other);
            const Camera camera =
                viewCamera(previous, current, row.alpha, kShooter, yaw, row.pitch);
            CAPTURE(camera.yaw);
            CAPTURE(camera.pitch);
            CHECK(isNear(camera.yaw, row.expectedYaw, kDegreeTolerance));
            CHECK(isNear(camera.pitch, row.expectedPitch, kDegreeTolerance));
        }
    }

    // The sixth row: the shot of the next tick goes where the camera looks. Slot 0 stands at rest
    // on its spawn point and fires at the west wall, 512 units away, with a restored recoilOffset
    // of (3, -2). The camera is the one of the state before the tick.
    {
        INFO("row: a shot with the restored recoilOffset (3, -2)");
        const float westWallX = -1024.0f;
        PlayingWorld round;
        World &world = round.world;
        readyShot(world, kShooter, {3.0f, -2.0f});
        const WorldState before = world.state();
        const Camera camera = viewCamera(before, before, 1.0f, kShooter, kWallYaw, 0.0f);

        advance(world, kShooter, wallFire());
        const GameEvent impact = theEvent(world, EventType::Impact);

        // Where the ray of the two angles from the eye of the camera meets the wall.
        const auto wallPoint = [&](float rayYaw, float rayPitch) {
            const glm::vec3 forward = viewForward(rayYaw, rayPitch);
            REQUIRE(forward.x < 0.0f);
            return camera.eye + forward * ((westWallX - camera.eye.x) / forward.x);
        };
        const glm::vec3 aimed = wallPoint(camera.yaw, camera.pitch);
        const float radius =
            currentSpread(world.state(), kShooter) * glm::distance(camera.eye, aimed);
        // The recoil moves the aim by much more than the spread disc is wide, so the disc of a
        // camera without the recoil does not hold the shot.
        const float moved =
            glm::distance(wallPoint(kWallYaw, 0.0f), wallPoint(kWallYaw - 2.0f, 3.0f));
        REQUIRE(moved > 4.0f * (radius + kPointTolerance));

        glm::vec3 offset = impact.pos2 - aimed;
        const std::string end =
            visuals::text(impact.pos2) + ", the camera aims at " + visuals::text(aimed);
        CAPTURE(end);
        CAPTURE(radius);
        CHECK(std::abs(offset.x) <= kPointTolerance); // on the wall
        offset.x = 0.0f;
        CHECK(glm::length(offset) <= radius + kPointTolerance);
    }
}
