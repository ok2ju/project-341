#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/gunner.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/world_state.h"

#include "acceptance/T22-aiming-and-gunplay/gunfight.h"

#include <glm/glm.hpp>

#include <algorithm>

using namespace p341;
using namespace gunfight;

// The rules of `Gunner` that no acceptance test of T22 covers.

namespace {

constexpr int kDifficulty = decide::kDifficulty;

// A floor of height 128 that is 64 wide in Y, with a lower floor on both sides. The two players
// start on it 400 units apart along X and see each other, so a strafe moves along Y.
constexpr float kHighFloor = 128.0f;
constexpr float kRoomX = 320.0f;
constexpr float kRoomY = 416.0f;
constexpr float kRoomTop = 384.0f;
constexpr float kDuelX = 200.0f;
constexpr float kEdge = 32.0f; // from the bot, well inside kStrafeLookAhead

MapData ridgeMap(float fall) {
    const float low = kHighFloor - fall;
    const float originZ = kHighFloor + decide::kFloorOriginZ;
    return nav::roomMap({-kRoomX, -kRoomY, 0.0f}, {kRoomX, kRoomY, kRoomTop},
                        movement::box({-kRoomX, -kEdge, 0.0f}, {kRoomX, kEdge, kHighFloor}) +
                            movement::box({-kRoomX, -kRoomY, 0.0f}, {kRoomX, -kEdge, low}) +
                            movement::box({-kRoomX, kEdge, 0.0f}, {kRoomX, kRoomY, low}),
                        movement::spawn({-kDuelX, 0.0f, originZ}, decide::kEast, 0) +
                            movement::spawn({kDuelX, 0.0f, originZ}, decide::kWest, 1));
}

// Loops up to the first decision for Fight with a target.
void loopToFight(Duel &duel) {
    const int mostCalls = difficultyRow(kDifficulty).reactionTicks + (2 * kDecisionTicks);
    for (int call = 0; call < mostCalls && (duel.bot.goal().kind != GoalKind::Fight ||
                                            duel.gunner().target() == kNoTarget);
         ++call) {
        duel.loop();
    }
    REQUIRE(duel.bot.goal().kind == GoalKind::Fight);
    REQUIRE(duel.gunner().target() == kEnemy);
}

} // namespace

// Decision 416. A floor that is one step lower is no drop, and one that is deeper is.
TEST_CASE("gunner: a strafe goes down a step and not down a deeper fall (table: 2 rows)") {
    const float step = MoveTuning{}.stepHeight;
    struct Row {
        float fall;
        bool isDrop;
    };
    for (const Row &row : {Row{step, false}, Row{step + 1.0f, true}}) {
        CAPTURE(row.fall);
        const Place place(ridgeMap(row.fall));
        Duel duel(place, decide::plainConfig(1), kDifficulty);
        loopToFight(duel);
        duel.hasReload = true;
        const float startZ = duel.player().origin.z;
        float lowestZ = startZ;
        int movingCalls = 0;
        for (int call = 0; call < 2 * kStrafeMaxTicks; ++call) {
            duel.loop();
            movingCalls += follow::moves(duel.cmd) ? 1 : 0;
            lowestZ = std::min(lowestZ, duel.player().origin.z);
        }
        CHECK((movingCalls == 0) == row.isDrop);
        CHECK((lowestZ < startZ - (step * 0.5f)) == !row.isDrop);
    }
}

// PLAN 9, "it strafes left and right while it fights". The goal stays Fight up to the next
// decision, also when the enemy is gone. A reload in that time gives no strafe.
TEST_CASE("gunner: a reload gives no strafe when the enemy of the goal Fight is out of sight") {
    Duel duel(openField(), decide::plainConfig(1), kDifficulty);
    meet(duel);
    loopToFight(duel);
    while (!decide::isDecisionCall(duel.world, kBot)) {
        duel.loop();
    }
    REQUIRE(duel.bot.goal().kind == GoalKind::Fight);
    duel.hide(kEnemy);
    shots::editPlayer(duel.world, kBot, [](PlayerState &player) { player.magazine[0] = 0; });
    int reloadCalls = 0;
    int movingCalls = 0;
    for (int call = 1; call < kDecisionTicks; ++call) {
        duel.loop();
        REQUIRE(duel.bot.goal().kind == GoalKind::Fight);
        REQUIRE_FALSE(duel.sees(kEnemy));
        reloadCalls += duel.player().reloadTimer > 0 ? 1 : 0;
        movingCalls += follow::moves(duel.cmd) ? 1 : 0;
    }
    CHECK(reloadCalls > 0);
    CHECK(movingCalls == 0);
}
