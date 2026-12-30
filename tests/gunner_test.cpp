#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/gunner.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/view.h"
#include "sim/world_state.h"

#include "acceptance/T22-aiming-and-gunplay/gunfight.h"
#include "acceptance/T32-characters-3-to-6/roster.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <optional>
#include <span>

using namespace p341;
using namespace gunfight;

// The rules of `Gunner` that no acceptance test of T22 and T32 covers.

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

// An enemy on the floor, `distance` units east of `kBotSpot`.
Belief beliefAhead(float distance, glm::vec3 velocity = glm::vec3(0.0f)) {
    return {.slot = static_cast<std::uint8_t>(kEnemy),
            .source = BeliefSource::Seen,
            .age = 0,
            .position = kBotSpot + glm::vec3(distance, 0.0f, 0.0f),
            .velocity = velocity,
            .grounded = true};
}

// A bot that stands and turns for one second with a sure aim and the weapon `row`. It knows
// `target`, which stays as it is. Returns how often it holds fire.
int firesAt(Rig &rig, const WeaponRow &row, const Belief &target) {
    rig.row = row;
    rig.level = difficultyRow(kMaxDifficulty);
    rig.level.aimError = 0.0f;
    int fires = 0;
    for (int call = 0; call < kTickRate; ++call) {
        UserCmd turn = senses::holdStill(rig.world, kBot);
        turn.yaw = rig.cmd.yaw;
        turn.pitch = rig.cmd.pitch;
        rig.world.tick(senses::holdStillBut(rig.world, kBot, turn));
        rig.gunner.plan(rig.world, rig.row, rig.level, {&target, 1}, kEnemy, rig.rng);
        rig.cmd = rig.gunner.act(rig.world, UserCmd{}, viewOf(decide::playerOf(rig.world, kBot)));
        fires += holds(rig.cmd, kButtonFire) ? 1 : 0;
    }
    REQUIRE(rig.gunner.target() == kEnemy);
    return fires;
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

// `planStrafe` looks for a drop across the view of the weapon. A skill turns the view away from it,
// and the strafe has to stay on the way that was checked.
TEST_CASE("gunner: a strafe keeps its direction in the world while a skill has the view") {
    constexpr float kSkillTurn = 150.0f; // degrees from the view of the weapon
    constexpr float kTolerance = 0.001f;
    Duel duel(openField(), decide::plainConfig(1), kDifficulty);
    meet(duel);
    loopToFight(duel);
    duel.hasReload = true; // a bot with the base weapon strafes only in a reload
    duel.loop();
    const auto wayOf = [](const UserCmd &cmd) {
        return glm::normalize((viewForward(cmd.yaw, 0.0f) * cmd.forward) +
                              (viewRight(cmd.yaw) * cmd.right));
    };
    Gunner gunner = duel.gunner();
    const UserCmd noMove{};
    const ViewAngles idle{.yaw = 0.0f, .pitch = 0.0f};
    const UserCmd plain = gunner.act(duel.world, noMove, idle);
    REQUIRE(isStrafe(plain));
    const ViewAngles skillView{.yaw = duel.player().yaw + kSkillTurn, .pitch = 0.0f};
    const UserCmd turned = gunner.act(duel.world, noMove, idle, skillView);
    REQUIRE(turnSize(viewOf(plain), viewOf(turned)) > 1.0f);
    CHECK(glm::distance(wayOf(plain), wayOf(turned)) <= kTolerance);
}

// T32, "Bots", Weapons. The acceptance tests check `projectileAim` alone.
TEST_CASE("gunner: the view follows the lead and the arc of a projectile (table: 2 weapons)") {
    constexpr float kDistance = 500.0f;
    const Belief target = beliefAhead(kDistance, {0.0f, MoveTuning{}.maxSpeed, 0.0f});
    for (const roster::Gun &gun : roster::splashGuns()) {
        CAPTURE(gun.name);
        Rig rig(1);
        CHECK(firesAt(rig, gun.row(), target) > 0);
        const PlayerState &player = decide::playerOf(rig.world, kBot);
        const std::optional<ProjectileAim> aim = projectileAim(player, gun.row(), target, false);
        REQUIRE(aim.has_value());
        REQUIRE(turnSize(aim->view, viewTo(player, target.position)) > 1.0f);
        CHECK(turnSize(viewOf(rig.cmd), aim->view) <= kAngleTolerance);
    }
}

// The own splash counts from the led point and not from the present place of the enemy.
TEST_CASE("gunner: the own splash looks at the led point (table: 2 weapons and 2 ways)") {
    constexpr float kMargin = 2.0f;
    const float run = MoveTuning{}.maxSpeed;
    for (const roster::Gun &gun : roster::splashGuns()) {
        const float limit = gun.row().splashRadius + kPlayerMaxs.x;
        for (const bool isComing : {true, false}) {
            CAPTURE(gun.name);
            CAPTURE(isComing);
            const Belief target = isComing ? beliefAhead(limit + kMargin, {-run, 0.0f, 0.0f})
                                           : beliefAhead(limit - kMargin, {run, 0.0f, 0.0f});
            Rig rig(1);
            CHECK((firesAt(rig, gun.row(), target) > 0) == !isComing);
        }
    }
}

// The straight way to the feet of the enemy ends on the wall, inside the splash. An arc goes over.
TEST_CASE("gunner: a low near wall stops the launcher and not the lobber (table: 2 weapons)") {
    constexpr float kWall = 100.0f; // units from the bot
    constexpr float kWallHeight = 42.0f;
    constexpr float kDistance = 450.0f;
    const float x = kBotSpot.x + kWall;
    const Place place(
        nav::roomMap(decide::kFieldMins, decide::kFieldMaxs,
                     movement::box({x, -200.0f, 0.0f}, {x + 8.0f, 200.0f, kWallHeight}, "wall"),
                     movement::spawn(decide::spawnSpot(0, 0), decide::kEast, 0) +
                         movement::spawn(decide::spawnSpot(1, 0), decide::kWest, 1)));
    for (const roster::Gun &gun : roster::splashGuns()) {
        CAPTURE(gun.name);
        Rig rig(1);
        players::loadWorld(rig.world, place.map, decide::plainConfig(1), decide::kSeed);
        rig.world.tick(senses::holdStill(rig.world));
        senses::placeLooking(rig.world, kBot, kBotSpot, decide::kEast);
        CHECK((firesAt(rig, gun.row(), beliefAhead(kDistance)) > 0) == gun.row().gravity);
    }
}
