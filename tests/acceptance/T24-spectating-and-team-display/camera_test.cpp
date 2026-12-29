#include <doctest/doctest.h>

#include "team_view.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

using namespace p341;

namespace {

constexpr int kViewSlot = 3;
constexpr std::array<float, 3> kAlphas = {0.0f, 0.5f, 1.0f};
constexpr float kAngleTolerance = 0.001f;

// The watched player after one tick.
struct Pose {
    glm::vec3 origin{0.0f};
    float yaw = 0.0f;
    float pitch = 0.0f;
    RecoilOffset recoil = {};
    bool isCrouched = false;
};

// The camera at the alphas 0, 0.5 and 1.
struct Row {
    std::string name;
    Pose previous;
    Pose current;
    std::array<glm::vec3, 3> eye;
    std::array<float, 3> yaw; // the same direction with 360 more or less is right too
    std::array<float, 3> pitch;
};

void pose(WorldState &state, const Pose &pose) {
    PlayerState &player = scene::playerOf(state, kViewSlot);
    player.origin = pose.origin;
    player.yaw = pose.yaw;
    player.pitch = pose.pitch;
    player.recoilOffset = pose.recoil;
    player.crouched = pose.isCrouched;
}

// The angle between two yaws, on the short way.
float yawError(float yaw, float target) { return std::abs(std::remainder(yaw - target, 360.0f)); }

} // namespace

// Criterion R3 (ADR 7, D77). The eye is 26 over the origin, or 12 when the player is crouched
// (PLAN 5). The angles of each row are written out, so the test has no blend of its own.
TEST_CASE(
    "spectator camera: the eye and the angles with their recoil are blended and the yaw takes "
    "the short way (table: 12 rows at 3 alphas)") {
    const std::array<glm::vec3, 3> still = {
        glm::vec3(0.0f, 0.0f, 26.0f), glm::vec3(0.0f, 0.0f, 26.0f), glm::vec3(0.0f, 0.0f, 26.0f)};
    const std::vector<Row> rows = {
        {"the player walks and turns",
         {.origin = {100.0f, -40.0f, 24.0f}, .yaw = 10.0f, .pitch = -10.0f},
         {.origin = {104.0f, -32.0f, 40.0f}, .yaw = 30.0f, .pitch = 20.0f},
         {{{100.0f, -40.0f, 50.0f}, {102.0f, -36.0f, 58.0f}, {104.0f, -32.0f, 66.0f}}},
         {10.0f, 20.0f, 30.0f},
         {-10.0f, 5.0f, 20.0f}},
        {"the player crouches",
         {},
         {.isCrouched = true},
         {{{0.0f, 0.0f, 26.0f}, {0.0f, 0.0f, 19.0f}, {0.0f, 0.0f, 12.0f}}},
         {0.0f, 0.0f, 0.0f},
         {0.0f, 0.0f, 0.0f}},
        {"the player stays crouched",
         {.isCrouched = true},
         {.isCrouched = true},
         {{{0.0f, 0.0f, 12.0f}, {0.0f, 0.0f, 12.0f}, {0.0f, 0.0f, 12.0f}}},
         {0.0f, 0.0f, 0.0f},
         {0.0f, 0.0f, 0.0f}},
        {"170 to -170 goes through 180",
         {.yaw = 170.0f},
         {.yaw = -170.0f},
         still,
         {170.0f, 180.0f, -170.0f},
         {0.0f, 0.0f, 0.0f}},
        {"-170 to 170 goes through 180",
         {.yaw = -170.0f},
         {.yaw = 170.0f},
         still,
         {-170.0f, 180.0f, 170.0f},
         {0.0f, 0.0f, 0.0f}},
        {"350 to 10 goes through 0",
         {.yaw = 350.0f},
         {.yaw = 10.0f},
         still,
         {350.0f, 0.0f, 10.0f},
         {0.0f, 0.0f, 0.0f}},
        {"a yaw that is more than one turn away",
         {.yaw = 730.0f},
         {.yaw = -10.0f},
         still,
         {10.0f, 0.0f, -10.0f},
         {0.0f, 0.0f, 0.0f}},
        {"recoil at both ends",
         {.yaw = 40.0f, .pitch = 10.0f, .recoil = {.pitch = 2.0f, .yaw = 1.0f}},
         {.yaw = 50.0f, .pitch = 20.0f, .recoil = {.pitch = 6.0f, .yaw = -3.0f}},
         still,
         {41.0f, 44.0f, 47.0f},
         {12.0f, 19.0f, 26.0f}},
        {"recoil before the tick only",
         {.recoil = {.pitch = 4.0f, .yaw = 2.0f}},
         {},
         still,
         {2.0f, 1.0f, 0.0f},
         {4.0f, 2.0f, 0.0f}},
        {"recoil after the tick only",
         {},
         {.recoil = {.pitch = 4.0f, .yaw = 2.0f}},
         still,
         {0.0f, 1.0f, 2.0f},
         {0.0f, 2.0f, 4.0f}},
        {"recoil turns the yaw over 180",
         {.yaw = 178.0f},
         {.yaw = 178.0f, .recoil = {.pitch = 0.0f, .yaw = 4.0f}},
         still,
         {178.0f, 180.0f, -178.0f},
         {0.0f, 0.0f, 0.0f}},
        // Each end stops at 89 (`recoiledView`), and the blend is between the two ends.
        {"recoil stops at the largest pitch",
         {.pitch = 86.0f, .recoil = {.pitch = 7.0f, .yaw = 0.0f}},
         {.pitch = 79.0f},
         still,
         {0.0f, 0.0f, 0.0f},
         {kMaxPitch, 84.0f, 79.0f}},
    };
    REQUIRE(rows.size() == 12U);

    const WorldState loaded = huds::loadedState(huds::matchConfig());
    for (const Row &row : rows) {
        WorldState previous = loaded;
        WorldState current = loaded;
        pose(previous, row.previous);
        pose(current, row.current);
        for (std::size_t i = 0; i < kAlphas.size(); ++i) {
            CAPTURE(row.name);
            const float alpha = kAlphas[i];
            CAPTURE(alpha);

            const Camera camera = spectatorCamera(previous, current, alpha, kViewSlot);

            CHECK_NEAR(camera.eye, row.eye[i]);
            CHECK_MESSAGE(yawError(camera.yaw, row.yaw[i]) <= kAngleTolerance,
                          "yaw " << camera.yaw << " is not " << row.yaw[i]);
            CHECK_NEAR(camera.pitch, row.pitch[i]);
        }
    }
}
