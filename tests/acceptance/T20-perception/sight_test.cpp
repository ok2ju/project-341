#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/perception.h"
#include "map/map.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/view.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "senses.h"

#include <glm/glm.hpp>

#include <cmath>
#include <string>
#include <vector>

using namespace p341;
using namespace senses;

namespace {

// The numbers of R1 in plan.md: "5° inside the limit" and "the bot pitch rises by 30°".
constexpr float kAngleMargin = 5.0f;
constexpr float kPitchRise = 30.0f;
constexpr float kSightDistance = 256.0f; // from the eye of the bot to the enemy origin

// The top of the low wall of R2. A player on the floor has its origin at Z 24, so its standing eye
// is at Z 50 and its crouched eye at Z 36. The tests check the rays, not these numbers.
constexpr float kLowWallTop = 38.0f;

// The room with one low wall: X 0 to 16, Y -64 to 64, Z 0 to kLowWallTop.
MapData lowWallMap() {
    return movement::roomMap(
        movement::box({0.0f, -64.0f, 0.0f}, {16.0f, 64.0f, kLowWallTop}, "wall"));
}

} // namespace

// Criterion A1. The three rows share the two origins. The row "behind the bot" differs from the
// contrast only in the yaw of the bot, and the row "behind a wall" only in the wall.
TEST_CASE("sight: no belief about a silent enemy behind the bot or behind a wall") {
    struct Row {
        const char *name;
        bool hasWall;
        float botYaw;
        bool isInView;
        bool isSeen;
    };
    const std::vector<Row> rows = {
        {"in front with a clear ray", false, 0.0f, true, true},
        {"behind the bot", false, 180.0f, false, false},
        {"in front behind a wall", true, 0.0f, true, false},
    };
    const MapData open = shots::arena();
    const MapData walled = shots::wallMap();
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World world;
        shots::startPlaying(world, row.hasWall ? walled : open, neutralMatchConfig());
        shots::placeDuel(world);
        look(world, kBot, row.botYaw);
        REQUIRE((viewAngle(world, kBot, kEnemy) <= kViewHalfAngle) == row.isInView);
        REQUIRE(hasClearRay(world, kBot, kEnemy) == !row.hasWall);

        Mind mind;
        players::BrokenTicks wrong;
        int sounds = 0;
        for (int call = 1; call <= kTickRate; ++call) {
            loop(world, mind);
            sounds += soundCount(world, kEnemy);
            const bool isRight =
                row.isSeen ? seesNow(world, mind.bot, kEnemy) && mind.bot.beliefs().size() == 1U
                           : mind.bot.beliefs().empty();
            wrong.add(call, !isRight);
        }
        const std::string beliefs = text(mind.bot);
        CAPTURE(beliefs);
        CAPTURE(wrong.firstTick);
        // The enemy stood still and made no sound.
        REQUIRE(sounds == 0);
        REQUIRE(shots::isNearPoint(players::playerOf(world, kEnemy).origin, shots::kTargetSpot));
        CHECK(wrong.count == 0);
    }
}

// Criterion R1 (decision 23, owner answer 1). The enemy origin is kSightDistance from the eye of
// the bot, in the direction `yaw` and `pitch`. So the angle of the sight rule is the angle between
// two view directions, with no part from the eye height. The enemy is in the air for the one loop
// of its row, and falls under 0.1 units in it.
TEST_CASE("sight: the view is a cone of kViewHalfAngle around the view direction") {
    const float inside = kViewHalfAngle - kAngleMargin;
    const float outside = kViewHalfAngle + kAngleMargin;
    // Each angle alone is inside the limit. Together they are outside it: 65.6 degrees.
    const float both = kViewHalfAngle - (2.0f * kAngleMargin);
    struct Row {
        const char *name;
        float yaw;      // of the enemy, from the yaw of the bot
        float pitch;    // of the enemy, from the horizon
        float botPitch; // the view of the bot
        bool isSeen;
    };
    const std::vector<Row> rows = {
        {"inside the limit to the left", inside, 0.0f, 0.0f, true},
        {"inside the limit to the right", -inside, 0.0f, 0.0f, true},
        {"outside the limit to the left", outside, 0.0f, 0.0f, false},
        {"outside the limit to the right", -outside, 0.0f, 0.0f, false},
        {"above the limit at pitch 0", 0.0f, outside, 0.0f, false},
        {"the same enemy after the pitch rises", 0.0f, outside, kPitchRise, true},
        {"to the left and up", both, both, 0.0f, false},
    };
    const MapData map = shots::arena();
    World world;
    shots::startPlaying(world, map, neutralMatchConfig());
    for (const Row &row : rows) {
        CAPTURE(row.name);
        placeLooking(world, kBot, shots::kShooterSpot, 0.0f, row.botPitch);
        players::placeInAir(world, kEnemy,
                            shots::eyeOf(world, kBot) +
                                (kSightDistance * viewForward(row.yaw, row.pitch)));
        Mind mind;
        loop(world, mind);

        const float angle = viewAngle(world, kBot, kEnemy);
        CAPTURE(angle);
        REQUIRE(hasClearRay(world, kBot, kEnemy));
        REQUIRE(std::abs(angle - kViewHalfAngle) >= kAngleMargin - 1.0f);
        REQUIRE((angle < kViewHalfAngle) == row.isSeen);
        const std::string beliefs = text(mind.bot);
        CAPTURE(beliefs);
        CHECK(seesNow(world, mind.bot, kEnemy) == row.isSeen);
        CHECK(mind.bot.beliefs().empty() == !row.isSeen);
    }
}

// Criterion R2 (PLAN 5, PLAN 9), the wall rows. The ray starts at the eye, so the crouch of the bot
// decides it. The ray ends at the enemy origin, so a free line to the head of the enemy gives
// nothing.
TEST_CASE("sight: the ray goes from the eye of the bot to the origin of the enemy") {
    struct Row {
        const char *name;
        float botX;
        float enemyX;
        bool isCrouched;
        bool isSeen;
        bool isHeadFree; // the row needs a clear ray from the eye to the head of the enemy
    };
    const std::vector<Row> rows = {
        {"a standing bot near the low wall", -128.0f, 384.0f, false, true, false},
        {"a crouched bot at the same origin", -128.0f, 384.0f, true, false, false},
        {"a low wall near the enemy that hides its origin and not its head", -384.0f, 128.0f, false,
         false, true},
    };
    const MapData map = lowWallMap();
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World world;
        shots::startPlaying(world, map, neutralMatchConfig());
        players::placeOnGround(world, kBot, {row.botX, 0.0f, 24.0f}, row.isCrouched);
        players::placeOnGround(world, kEnemy, {row.enemyX, 0.0f, 24.0f});
        look(world, kBot, 0.0f);

        Mind mind;
        players::BrokenTicks wrong;
        for (int call = 1; call <= 10; ++call) {
            loop(world, mind);
            const bool isRight =
                row.isSeen ? seesNow(world, mind.bot, kEnemy) : mind.bot.beliefs().empty();
            wrong.add(call, !isRight);
        }
        // The fixture, read after the loops: the bot kept its stance, the enemy is in the view, and
        // the wall decides the ray to the origin. In the last row the head of the enemy is in
        // plain sight.
        REQUIRE(players::playerOf(world, kBot).crouched == row.isCrouched);
        REQUIRE(viewAngle(world, kBot, kEnemy) <= kViewHalfAngle);
        REQUIRE(hasClearRay(world, kBot, kEnemy) == row.isSeen);
        if (row.isHeadFree) {
            REQUIRE(hasClearRay(world, kBot, shots::targetPoint(world, kEnemy, HitZone::Head)));
        }
        const std::string beliefs = text(mind.bot);
        CAPTURE(beliefs);
        CAPTURE(wrong.firstTick);
        CHECK(wrong.count == 0);
    }
}

// Criterion R2, the last sentence: the ray tests the map only. A teammate or a second enemy stands
// on the ray, inside it with its whole box.
TEST_CASE("sight: a player that stands on the ray hides nothing") {
    struct Row {
        const char *name;
        int blocker;
    };
    const std::vector<Row> rows = {
        {"a teammate", kMate},
        {"a second enemy", kEnemy2},
    };
    const MapData map = shots::arena();
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World world;
        shots::startPlaying(world, map, twoPerTeam());
        shots::placeDuel(world);
        look(world, kBot, 0.0f);
        players::placeOnGround(world, row.blocker, {0.0f, 0.0f, 24.0f});

        const glm::vec3 eye = shots::eyeOf(world, kBot);
        const PlayerState &blocker = players::playerOf(world, row.blocker);
        REQUIRE(shots::entryPoint(eye, players::playerOf(world, kEnemy).origin - eye,
                                  players::boxMins(blocker), players::boxMaxs(blocker))
                    .has_value());
        REQUIRE(hasClearRay(world, kBot, kEnemy));

        Mind mind;
        players::BrokenTicks wrong;
        for (int call = 1; call <= 10; ++call) {
            loop(world, mind);
            wrong.add(call, !seesNow(world, mind.bot, kEnemy));
        }
        const std::string beliefs = text(mind.bot);
        CAPTURE(beliefs);
        CAPTURE(wrong.firstTick);
        CHECK(wrong.count == 0);
    }
}
