#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/gunner.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/weapon.h"
#include "sim/world_state.h"

#include "gunfight.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <vector>

using namespace p341;
using namespace gunfight;

namespace {

constexpr int kDifficulty = decide::kDifficulty;

constexpr glm::vec3 kNear = kBotSpot + glm::vec3(192.0f, 64.0f, 0.0f);
constexpr glm::vec3 kNearToo = kBotSpot + glm::vec3(192.0f, -64.0f, 0.0f); // the same distance
constexpr glm::vec3 kFar = kBotSpot + glm::vec3(448.0f, 0.0f, 0.0f);

} // namespace

// Criterion R8, the rule of "Target" with a Gunner alone. In the last call the enemies of the
// column `last` are visible, and the other one is a memory.
TEST_CASE("target: the enemy of the fight comes first and then the nearest one that is ready") {
    struct Row {
        const char *name;
        glm::vec3 spot;             // of slot 5
        glm::vec3 spot2;            // of slot 6
        std::vector<int> reactedTo; // visible for the whole reaction
        std::vector<int> last;
        int fightSlot;
        int target;
    };
    const std::vector<Row> rows{
        {"the nearest is slot 6", kFar, kNear, {5, 6}, {5, 6}, kNoFight, 6},
        {"the nearest is slot 5", kNear, kFar, {5, 6}, {5, 6}, kNoFight, 5},
        {"a tie", kNear, kNearToo, {5, 6}, {5, 6}, kNoFight, 5},
        {"the fight is with the far one", kFar, kNear, {5, 6}, {5, 6}, 5, 5},
        {"the enemy of the fight is out of sight", kNear, kFar, {5, 6}, {6}, 5, 6},
        {"the near one is not ready", kFar, kNear, {5}, {5, 6}, kNoFight, 5},
        {"the enemy of the fight is not ready", kFar, kNear, {5}, {5, 6}, 6, 5},
        {"only an enemy that is not ready", kFar, kNear, {5}, {6}, 6, kNoTarget},
        {"only a memory", kNear, kFar, {5}, {}, 5, kNoTarget},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        Rig rig(2);
        senses::placeLooking(rig.world, kEnemy, row.spot, decide::kWest);
        senses::placeLooking(rig.world, kEnemy2, row.spot2, decide::kWest);
        rig.seen = row.reactedTo;
        rig.loopStill(row.fightSlot, rig.level.reactionTicks + 1);
        rig.seen = row.last;
        rig.remembered = row.reactedTo;
        rig.loopStill(row.fightSlot);
        CHECK(rig.gunner.target() == row.target);
    }
}

// Criterion R8, the same rule with the goal of the bot.
TEST_CASE("target: the enemy of the goal Fight stays the target until the next decision") {
    constexpr glm::vec3 kCloser = kBotSpot + glm::vec3(160.0f, 32.0f, 0.0f);
    Duel duel(openField(), decide::plainConfig(2), kDifficulty);
    duel.putBot(kBotSpot, {.yaw = decide::kEast, .pitch = 0.0f});
    duel.show(kEnemy, kNear);
    duel.show(kEnemy2, kFar);
    duel.loopStill(difficultyRow(kDifficulty).reactionTicks + 1);
    do {
        duel.loopStill();
    } while (!decide::isDecisionCall(duel.world, kBot));
    REQUIRE(duel.bot.goal().kind == GoalKind::Fight);
    REQUIRE(duel.bot.goal().slot == kEnemy);
    CHECK(duel.gunner().target() == kEnemy);

    duel.show(kEnemy2, kCloser);
    int wrongCalls = 0;
    for (int call = 1; call < kDecisionTicks; ++call) {
        duel.loopStill();
        REQUIRE(duel.sees(kEnemy2));
        REQUIRE(duel.bot.goal().slot == kEnemy);
        wrongCalls += duel.gunner().target() != kEnemy ? 1 : 0;
    }
    CHECK(wrongCalls == 0);
    duel.loopStill();
    REQUIRE(decide::isDecisionCall(duel.world, kBot));
    REQUIRE(duel.bot.goal().slot == kEnemy2);
    CHECK(duel.gunner().target() == kEnemy2);
}

// Criterion R8, night choice 1. The enemy stands in the unlocked zone, so its counter runs, and the
// goal Zone of a bot with half health scores more than Fight.
TEST_CASE("target: a bot with the goal Zone stands and fires at a visible enemy") {
    constexpr int kHalfHealth = kFullHealth / 2;
    constexpr int kRunCalls = 4 * kTickRate;
    constexpr int kFewestShots = 3;
    constexpr glm::vec3 kWestOfZone{-384.0f, 0.0f, decide::kFloorOriginZ};
    constexpr glm::vec3 kInZone{0.0f, 0.0f, decide::kFloorOriginZ};
    const float fight = kFightScoreBase + (kFightScoreHealth * 0.5f);
    REQUIRE(fight < kZoneScoreContested);

    Duel duel(zoneField(), decide::zoneConfig(1, decide::kUnlockSoon), kDifficulty);
    duel.putBot(kWestOfZone, {.yaw = decide::kEast, .pitch = 0.0f});
    duel.show(kEnemy, kInZone);
    shots::editPlayer(duel.world, kBot, [](PlayerState &player) { player.health = kHalfHealth; });
    duel.hasRefill = true; // in a reload the bot walks on into the zone, and its counter stops
    int fightCalls = 0;
    int targetCalls = 0;
    int movingCalls = 0; // with a target
    int shotCount = 0;
    float topShotSpeed = 0.0f;
    for (int call = 0; call < kRunCalls; ++call) {
        duel.loop();
        fightCalls += duel.bot.goal().kind == GoalKind::Fight ? 1 : 0;
        if (duel.gunner().target() == kEnemy) {
            ++targetCalls;
            movingCalls += follow::moves(duel.cmd) ? 1 : 0;
        }
        if (hasFired(duel.world, kBot)) {
            ++shotCount;
            topShotSpeed = std::max(topShotSpeed, speedOf(duel.player()));
        }
    }
    CHECK(duel.bot.goal().kind == GoalKind::Zone);
    CHECK(fightCalls == 0);
    CHECK(targetCalls > 0);
    CHECK(movingCalls == 0);
    CHECK(shotCount >= kFewestShots);
    CHECK(topShotSpeed <= kSpreadSpeedMin);
}
