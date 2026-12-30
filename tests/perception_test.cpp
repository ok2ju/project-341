#include <doctest/doctest.h>

#include "bots/perception.h"
#include "sim/world.h"

#include "acceptance/T20-perception/senses.h"
#include "acceptance/T32-characters-3-to-6/roster.h"

#include <glm/glm.hpp>

using namespace p341;
using namespace players;

// Decision 549. Two bots that touch inside a cloud see each other, and none sees further. The enemy
// makes no sound.
TEST_CASE("perception: a cloud does not hide an enemy at the touch distance (table: both sides)") {
    const glm::vec3 spot{0.0f, 0.0f, 24.0f};
    const MapData map = shots::arena();
    for (const float beyond : {-0.5f, 0.5f}) {
        CAPTURE(beyond);
        World world;
        shots::startPlaying(world, map, neutralMatchConfig());
        senses::placeLooking(world, roster::kUser, spot, 0.0f);
        senses::placeLooking(world, roster::kEnemy,
                             spot + glm::vec3(kTouchDistance + beyond, 0.0f, 0.0f), 0.0f);
        skills::setAreas(world, {roster::areaOf(roster::smoke(), spot, roster::kUser, 9)});
        senses::Mind mind(roster::kUser);
        senses::loop(world, mind);
        CHECK(senses::seesNow(world, mind.bot, roster::kEnemy) == (beyond < 0.0f));
    }
}

// Decision 549: "The angle of the view and the walls count as before."
TEST_CASE("perception: a wall and the angle of the view hide a near enemy (table: 3 rows)") {
    constexpr float kApart = 40.0f; // between the origins: 10 units between the two boxes
    REQUIRE(kApart < kTouchDistance);
    const glm::vec3 spot{0.0f, 0.0f, 24.0f};
    struct Row {
        bool hasWall;
        float yaw;
        bool isSeen;
    };
    for (const Row &row :
         {Row{false, 0.0f, true}, Row{true, 0.0f, false}, Row{false, 180.0f, false}}) {
        CAPTURE(row.hasWall);
        CAPTURE(row.yaw);
        const MapData map = skills::arena(
            row.hasWall ? movement::box({19.0f, -64.0f, 0.0f}, {21.0f, 64.0f, 128.0f}, "wall")
                        : "");
        World world;
        shots::startPlaying(world, map, neutralMatchConfig());
        senses::placeLooking(world, roster::kUser, spot, row.yaw);
        senses::placeLooking(world, roster::kEnemy, spot + glm::vec3(kApart, 0.0f, 0.0f), 0.0f);
        senses::Mind mind(roster::kUser);
        senses::loop(world, mind);
        CHECK(senses::seesNow(world, mind.bot, roster::kEnemy) == row.isSeen);
    }
}
