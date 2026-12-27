#include <doctest/doctest.h>

#include "render/camera.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/view.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "scene.h"

#include <glm/glm.hpp>

#include <vector>

using namespace p341;

namespace {

const int kHuman = 0;
const int kEnemy = 5;

// The slots of the boxes, in the order of the list.
std::vector<int> slotsOf(const PlayerBoxes &boxes) {
    REQUIRE(boxes.count >= 0);
    REQUIRE(boxes.count <= kMaxPlayers);
    std::vector<int> slots;
    for (int i = 0; i < boxes.count; ++i) {
        slots.push_back(boxes.boxes[static_cast<std::size_t>(i)].slot);
    }
    return slots;
}

} // namespace

// Criterion A1, and the worries "a drawn player jumps or lags because the blend uses the wrong
// state or alpha" and "the camera angles lag behind the mouse".
TEST_CASE("blend: alpha 0 and 0.5 and 1 give the previous and the middle and the current origin") {
    const MapData map = movement::flatMap();
    World world;
    scene::loadWorld(world, map, neutralMatchConfig());
    const WorldState spawned = world.state();

    // The two origins of each player differ on all three axes.
    const glm::vec3 humanFrom(-512.0f, 0.0f, 24.0f);
    const glm::vec3 humanTo(-504.0f, -10.0f, 40.0f);
    const glm::vec3 enemyFrom(512.0f, 0.0f, 24.0f);
    const glm::vec3 enemyTo(500.0f, 16.0f, 56.0f);
    const auto placed = [&](glm::vec3 human, glm::vec3 enemy, float yaw, float pitch) {
        return scene::stateWith(world, spawned, [&](WorldState &state) {
            PlayerState &player = scene::playerOf(state, kHuman);
            player.origin = human;
            player.yaw = yaw;
            player.pitch = pitch;
            scene::playerOf(state, kEnemy).origin = enemy;
        });
    };
    const WorldState previous = placed(humanFrom, enemyFrom, 10.0f, 5.0f);
    const WorldState current = placed(humanTo, enemyTo, 20.0f, -5.0f);
    // The newest mouse input. Neither state holds these angles.
    const float yaw = 123.5f;
    const float pitch = -45.25f;

    struct Row {
        float alpha;
        glm::vec3 human;
        glm::vec3 enemy;
    };
    const Row rows[] = {
        {0.0f, humanFrom, enemyFrom},
        {0.5f, (humanFrom + humanTo) * 0.5f, (enemyFrom + enemyTo) * 0.5f},
        {1.0f, humanTo, enemyTo},
    };
    for (const Row &row : rows) {
        CAPTURE(row.alpha);

        CHECK_NEAR(blendPosition(humanFrom, humanTo, row.alpha), row.human);

        const PlayerBoxes boxes = playerBoxes(previous, current, row.alpha, kHuman);
        REQUIRE(boxes.count == 1);
        CHECK(boxes.boxes[0].slot == kEnemy);
        CHECK_NEAR(boxes.boxes[0].mins, row.enemy + kPlayerMins);
        CHECK_NEAR(boxes.boxes[0].maxs, row.enemy + kPlayerMaxs);

        const Camera camera = viewCamera(previous, current, row.alpha, kHuman, yaw, pitch);
        CHECK_NEAR(camera.eye, row.human + glm::vec3(0.0f, 0.0f, kEyeHeight));
        CHECK(camera.yaw == yaw);
        CHECK(camera.pitch == pitch);
    }
}

// Criterion R1.
TEST_CASE("boxes: every living player but the viewer gets a box") {
    const MapData map = movement::spawnCountMap(2, 2);
    MatchConfig config = neutralMatchConfig();
    config.teamSize = 2; // slots 0, 1, 5 and 6 are active
    World world;
    scene::loadWorld(world, map, config);
    const WorldState spawned = world.state();
    const float alpha = 0.5f;

    // Everybody stands on a spawn point.
    const PlayerBoxes standing = playerBoxes(spawned, spawned, alpha, kHuman);
    REQUIRE(slotsOf(standing) == std::vector<int>{1, 5, 6});
    for (int i = 0; i < standing.count; ++i) {
        const PlayerBox &box = standing.boxes[static_cast<std::size_t>(i)];
        CAPTURE(int(box.slot));
        const glm::vec3 origin = scene::playerOf(spawned, box.slot).origin;
        CHECK_NEAR(box.mins, origin + kPlayerMins);
        CHECK_NEAR(box.maxs, origin + kPlayerMaxs);
    }
    CHECK(slotsOf(playerBoxes(spawned, spawned, alpha, kEnemy)) == std::vector<int>{0, 1, 6});

    // A dead player has no box.
    const WorldState oneDead = scene::stateWith(
        world, spawned, [](WorldState &state) { scene::playerOf(state, 5).alive = false; });
    CHECK(slotsOf(playerBoxes(spawned, oneDead, alpha, kHuman)) == std::vector<int>{1, 6});

    // A crouched player has the low box.
    const WorldState oneCrouched = scene::stateWith(
        world, spawned, [](WorldState &state) { scene::playerOf(state, 1).crouched = true; });
    const PlayerBoxes crouching = playerBoxes(spawned, oneCrouched, alpha, kHuman);
    REQUIRE(slotsOf(crouching) == std::vector<int>{1, 5, 6});
    const glm::vec3 teammate = scene::playerOf(spawned, 1).origin;
    CHECK_NEAR(crouching.boxes[0].mins, teammate + kPlayerMins);
    CHECK_NEAR(crouching.boxes[0].maxs.z, teammate.z + kPlayerCrouchMaxZ);

    // Slots 5 and 6 come from 40 units away. Slot 6 was dead there, so its old origin does not
    // count. Slot 5 was alive and is halfway.
    const glm::vec3 step(40.0f, 0.0f, 0.0f);
    const WorldState before = scene::stateWith(world, spawned, [&](WorldState &state) {
        scene::playerOf(state, 5).origin -= step;
        scene::playerOf(state, 6).origin -= step;
        scene::playerOf(state, 6).alive = false;
    });
    const PlayerBoxes arriving = playerBoxes(before, spawned, alpha, kHuman);
    REQUIRE(slotsOf(arriving) == std::vector<int>{1, 5, 6});
    CHECK_NEAR(arriving.boxes[1].mins,
               scene::playerOf(spawned, 5).origin - step * 0.5f + kPlayerMins);
    CHECK_NEAR(arriving.boxes[2].mins, scene::playerOf(spawned, 6).origin + kPlayerMins);
}

// Criterion R2.
TEST_CASE("camera: the eye height blends over a crouch change") {
    const MapData map = movement::flatMap();
    World world;
    scene::loadWorld(world, map, neutralMatchConfig());
    const WorldState standing = world.state();
    const WorldState crouched = scene::stateWith(
        world, standing, [](WorldState &state) { scene::playerOf(state, kHuman).crouched = true; });
    const glm::vec3 origin = scene::playerOf(standing, kHuman).origin;

    struct Row {
        float alpha;
        float height;
    };
    const Row rows[] = {
        {0.0f, kEyeHeight},
        {0.5f, (kEyeHeight + kCrouchEyeHeight) * 0.5f},
        {1.0f, kCrouchEyeHeight},
    };
    for (const Row &row : rows) {
        CAPTURE(row.alpha);
        const Camera camera = viewCamera(standing, crouched, row.alpha, kHuman, 0.0f, 0.0f);
        CHECK_NEAR(camera.eye, origin + glm::vec3(0.0f, 0.0f, row.height));
    }
}
