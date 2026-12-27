#include <doctest/doctest.h>

#include "shots.h"

#include <string>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace rounds;
using namespace shots;

namespace {

const glm::vec3 kWest(-256.0f, 0.0f, 24.0f);  // the shooter
const glm::vec3 kMiddle(0.0f, 0.0f, 24.0f);   // on the line
const glm::vec3 kEast(256.0f, 0.0f, 24.0f);   // on the line, behind the middle
const glm::vec3 kAside(512.0f, 64.0f, 24.0f); // the spawn point of slot 6, off the line

MatchConfig pairConfig() {
    MatchConfig config = neutralMatchConfig();
    config.teamSize = 2;
    return config;
}

} // namespace

// Criterion A4 (PLAN 8 Hit zones): a trace ignores a teammate. The control row swaps the two
// places: the enemy in the middle is hit, so the middle is on the line.
TEST_CASE("targets: a shot passes a teammate") {
    struct Row {
        std::string name;
        glm::vec3 teammate, enemy;
    };
    const std::vector<Row> rows = {
        {"the teammate stands in front of the enemy", kMiddle, kEast},
        {"control: the enemy stands in front of the teammate", kEast, kMiddle},
    };
    const MapData map = arena();
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World world;
        startPlaying(world, map, pairConfig());
        placeOnGround(world, kShooter, kWest);
        placeOnGround(world, kTeammate, row.teammate);
        placeOnGround(world, kTarget, row.enemy);
        const PlayerState teammateBefore = playerOf(world, kTeammate);

        shootAt(world, kShooter, targetPoint(world, kTarget, HitZone::Body));

        CHECK(sameBytes(playerOf(world, kTeammate), teammateBefore));
        CHECK(eventCount(world, EventType::Damage, kTeammate) == 0);
        CHECK(int{theEvent(world, EventType::Impact).other} == kTarget);
        const GameEvent damage = theEvent(world, EventType::Damage);
        CHECK(int{damage.player} == kTarget);
        REQUIRE(damage.amount > 0.0f);
        CHECK(playerOf(world, kTarget).health == kFullHealth - static_cast<int>(damage.amount));
    }
}

// Criterion A5 (PLAN 8 Hit zones): a trace ignores a dead player. Slot 0 shoots level at eye
// height, through the head box of the dead slot 5.
TEST_CASE("targets: a dead player does not stop a shot") {
    struct Row {
        std::string name;
        glm::vec3 enemy; // slot 6, alive
        int other;       // of the Impact event
    };
    const std::vector<Row> rows = {
        {"an enemy stands behind the dead player", kEast, kSecondEnemy},
        {"nobody stands behind the dead player", kAside, kNone},
    };
    const MapData map = arena();
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World world;
        startPlaying(world, map, pairConfig());
        placeOnGround(world, kShooter, kWest);
        placeOnGround(world, kTarget, kMiddle);
        placeOnGround(world, kSecondEnemy, row.enemy);
        kill(world, kTarget);
        const PlayerState deadBefore = playerOf(world, kTarget);

        advance(world, kShooter, fireAlong(0.0f));

        CHECK(sameBytes(playerOf(world, kTarget), deadBefore));
        CHECK(eventCount(world, EventType::Damage, kTarget) == 0);
        CHECK(eventCount(world, EventType::Death, kTarget) == 0);
        const GameEvent impact = theEvent(world, EventType::Impact);
        CHECK(int{impact.other} == row.other);
        const std::vector<GameEvent> damage = eventsOf(world, EventType::Damage);
        if (row.other == kNone) {
            // The east wall of the room stands at X 1024.
            const glm::vec3 onWall(1024.0f, 0.0f, eyeOf(world, kShooter).z);
            const std::string pos2 = vec(impact.pos2) + ", expected " + vec(onWall);
            CAPTURE(pos2);
            CHECK(isNearPoint(impact.pos2, onWall, hitTolerance(world, kShooter, onWall)));
            CHECK(damage.empty());
        } else {
            REQUIRE(damage.size() == 1U);
            CHECK(int{damage.front().player} == row.other);
        }
    }
}
