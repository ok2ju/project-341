#include <doctest/doctest.h>

#include "visuals.h"

#include "acceptance/T50-weapon-view-models/guns.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace shots;
using namespace weapons;
using namespace visuals;

// Criterion R6 (PLAN 10, decision 27), and the worry "the weapon view is outside the lower right
// or in front of the near plane or shown for a dead player". The points of the model are in camera
// space: +X right, +Y up, -Z forward (T50).
TEST_CASE("weapon view: the parts lie at the lower right behind the near plane and a dead or "
          "inactive view slot has none (table: 3 states and 2 window sizes)") {
    PlayingWorld round;
    World &world = round.world;
    const WorldState spawned = world.state();

    struct Row {
        std::string name;
        WorldState state;
    };
    const std::vector<Row> rows = {
        {"at rest", spawned},
        {"crouched", scene::stateWith(world, spawned,
                                      [](WorldState &state) {
                                          for (PlayerState &player : state.players) {
                                              player.crouched = true;
                                          }
                                      })},
        {"in the air at speed with a turned view",
         scene::stateWith(world, spawned,
                          [](WorldState &state) {
                              for (PlayerState &player : state.players) {
                                  player.origin.z += 100.0f;
                                  player.velocity = {320.0f, -100.0f, 200.0f};
                                  player.grounded = false;
                                  player.yaw = 135.0f;
                                  player.pitch = -40.0f;
                                  player.recoilOffset = {3.0f, -2.0f};
                              }
                          })},
    };
    struct Window {
        int width;
        int height;
    };
    const std::vector<Window> windows = {{1920, 1080}, {1024, 768}};
    const std::vector<guns::Gun> models = guns::all(); // by weapon ID

    for (const Row &row : rows) {
        for (const int viewSlot : {kShooter, kTarget}) {
            CAPTURE(row.name);
            CAPTURE(viewSlot);
            const std::uint8_t weapon = weaponInView(row.state, viewSlot);
            REQUIRE(int{weapon} != int{kNone});
            REQUIRE(std::size_t{weapon} < models.size());
            const guns::Gun &gun = models[weapon];
            CAPTURE(gun.look.modelFile);
            const std::vector<glm::vec3> points = guns::pointsOf(gun.model, gun.toView);
            int pointsOutside = 0;
            std::string firstOutside;
            for (const glm::vec3 point : points) {
                if (!(point.x > 0.0f && point.y < 0.0f && point.z < -kNearPlane)) {
                    firstOutside = pointsOutside == 0 ? visuals::text(point) : firstOutside;
                    ++pointsOutside;
                }
            }
            CAPTURE(firstOutside);
            CHECK(pointsOutside == 0);

            const guns::Bounds bounds = guns::boundsOf(points);
            const glm::vec3 centre = (bounds.mins + bounds.maxs) * 0.5f;
            for (const Window &window : windows) {
                CAPTURE(window.width);
                CAPTURE(window.height);
                const glm::vec4 clip =
                    projectionMatrix(kDefaultHorizontalFov, window.width, window.height) *
                    glm::vec4(centre, 1.0f);
                REQUIRE(clip.w > 0.0f);
                const float x = clip.x / clip.w;
                const float y = clip.y / clip.w;
                CAPTURE(x);
                CAPTURE(y);
                CHECK(x > 0.0f);
                CHECK(x < 1.0f);
                CHECK(y > -1.0f);
                CHECK(y < 0.0f);
            }
        }
    }

    // A dead view slot and a slot that is not active have no weapon view. The other player of the
    // same state keeps its own.
    players::kill(world, kShooter);
    const WorldState afterDeath = world.state();
    REQUIRE_FALSE(scene::playerOf(afterDeath, kShooter).alive);
    REQUIRE_FALSE(scene::playerOf(afterDeath, 3).active);
    CHECK(int{weaponInView(afterDeath, kShooter)} == int{kNone});
    CHECK(int{weaponInView(afterDeath, 3)} == int{kNone});
    CHECK(int{weaponInView(afterDeath, kTarget)} != int{kNone});
}
