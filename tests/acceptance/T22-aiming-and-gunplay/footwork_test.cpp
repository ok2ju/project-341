#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/gunner.h"
#include "bots/path_follower.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/weapon.h"
#include "sim/world_state.h"

#include "gunfight.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace p341;
using namespace gunfight;

namespace {

constexpr int kDifficulty = decide::kDifficulty;
constexpr int kHuman = 0;
constexpr int kEscort = 1;

bool isReloading(const Duel &duel) {
    return duel.player().reloadTimer > 0 || holds(duel.cmd, kButtonReload);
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

// --- The high floor of R10 -----------------------------------------------------------------------

// A floor of height 128 in a closed room. It is 640 long in X and goes from `south` to `north` in
// Y. The two players start on it 400 units apart along X and see each other, so a strafe moves
// along Y.
constexpr float kHighFloor = 128.0f;
constexpr float kRoomX = 320.0f;
constexpr float kRoomY = 416.0f;
constexpr float kRoomTop = 384.0f;
constexpr float kDuelX = 200.0f;
constexpr float kEdge = 32.0f; // from the bot, well inside kStrafeLookAhead
static_assert(kEdge < kStrafeLookAhead);

MapData highFloorMap(float south, float north) {
    const float originZ = kHighFloor + decide::kFloorOriginZ;
    return nav::roomMap({-kRoomX, -kRoomY, 0.0f}, {kRoomX, kRoomY, kRoomTop},
                        movement::box({-kRoomX, south, 0.0f}, {kRoomX, north, kHighFloor}, "floor"),
                        movement::spawn({-kDuelX, 0.0f, originZ}, decide::kEast, 0) +
                            movement::spawn({kDuelX, 0.0f, originZ}, decide::kWest, 1));
}

} // namespace

// Criterion R9, owner answer 5, with the magazine of the base weapon: the bot shoots it empty, so
// the run holds shots, pauses and a reload.
TEST_CASE("footwork: a bot stands while it shoots and in the pauses and strafes in a reload") {
    constexpr int kRunCalls = 12 * kTickRate;
    Duel duel(openField(), decide::plainConfig(1), kDifficulty);
    meet(duel);
    loopToFight(duel);
    int shootingCalls = 0;
    int reloadCalls = 0;
    int movesWhileShooting = 0;
    int callsWithNoStrafe = 0;
    int wrongButtons = 0; // walk, crouch or another button that a bot never holds
    int shotCount = 0;
    for (int call = 0; call < kRunCalls; ++call) {
        REQUIRE(duel.gunner().target() == kEnemy);
        REQUIRE(duel.bot.goal().kind == GoalKind::Fight);
        const int others = duel.cmd.buttons & ~(kButtonFire | kButtonReload);
        wrongButtons += others != 0 || duel.cmd.weapon != 0 ? 1 : 0;
        if (isReloading(duel)) {
            ++reloadCalls;
            callsWithNoStrafe += isStrafe(duel.cmd) ? 0 : 1;
        } else {
            ++shootingCalls;
            movesWhileShooting += follow::moves(duel.cmd) ? 1 : 0;
        }
        duel.loop();
        shotCount += hasFired(duel.world, kBot) ? 1 : 0;
    }
    CHECK(movesWhileShooting == 0);
    CHECK(callsWithNoStrafe == 0);
    CHECK(wrongButtons == 0);
    CHECK(shootingCalls > 0);
    CHECK(reloadCalls > shots::baseRow().reloadTicks);
    CHECK(shotCount > shots::baseRow().magazine); // the bot shoots again after a reload
}

// Criterion R9, the time of one direction. The reload never ends, so the strafe never stops.
TEST_CASE("footwork: a strafe keeps a direction for kStrafeMinTicks to kStrafeMaxTicks calls") {
    constexpr int kRunCalls = 20 * kTickRate;
    Duel duel(openField(), decide::plainConfig(1), kDifficulty);
    meet(duel);
    loopToFight(duel);
    duel.hasReload = true;
    StrafeRuns runs;
    int wrongCalls = 0;
    for (int call = 0; call < kRunCalls; ++call) {
        duel.loop();
        REQUIRE(duel.gunner().target() == kEnemy);
        wrongCalls += isStrafe(duel.cmd) ? 0 : 1;
        runs.add(duel.cmd.right);
    }
    CHECK(wrongCalls == 0);
    checkRuns(runs);
}

// Criterion R9, the refusal: no enemy is visible.
TEST_CASE("footwork: a reload with no visible enemy gives no strafe") {
    Duel duel(openField(), decide::plainConfig(1), kDifficulty);
    duel.putBot(kBotSpot, {.yaw = 0.0f, .pitch = 0.0f});
    shots::editPlayer(duel.world, kBot, [](PlayerState &player) { player.magazine[0] = 0; });
    int reloadCalls = 0;
    int movingCalls = 0;
    for (int call = 0; call < shots::baseRow().reloadTicks; ++call) {
        duel.loop();
        REQUIRE(duel.bot.beliefs().empty());
        reloadCalls += duel.player().reloadTimer > 0 ? 1 : 0;
        movingCalls += follow::moves(duel.cmd) ? 1 : 0;
    }
    CHECK(reloadCalls > 0);
    CHECK(movingCalls == 0);
}

// Criterion R10, owner answer 5. The first row is the contrast: the bot strafes to both sides.
TEST_CASE("footwork: a bot never strafes toward a drop and stays on its floor") {
    constexpr int kReloads = 3;     // plan.md
    constexpr int kStopCalls = 60;  // after a reload, until the bot stands again
    constexpr float kAcross = 0.5f; // of the wish direction, a clear part along Y
    constexpr float kFloorError = 1.0f;
    struct Row {
        const char *name;
        float south, north; // the edges of the floor
        bool hasSouthDrop, hasNorthDrop;
    };
    const std::vector<Row> rows{
        {"open floor", -kRoomY, kRoomY, false, false},
        {"a drop to the north", -kRoomY, kEdge, false, true},
        {"a drop to the south", -kEdge, kRoomY, true, false},
        {"a bridge with a drop on both sides", -kEdge, kEdge, true, true},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const Place place(highFloorMap(row.south, row.north));
        Duel duel(place, decide::plainConfig(1), kDifficulty);
        REQUIRE(duel.sees(kEnemy));
        loopToFight(duel);

        int southCalls = 0;
        int northCalls = 0;
        int movingCalls = 0;
        int callsTowardDrop = 0; // with the edge inside the look-ahead
        int fallenCalls = 0;
        for (int reload = 0; reload < kReloads; ++reload) {
            shots::editPlayer(duel.world, kBot,
                              [](PlayerState &player) { player.magazine[0] = 0; });
            int reloadCalls = 0;
            for (int call = 0; call < shots::baseRow().reloadTicks + kStopCalls; ++call) {
                duel.loop();
                REQUIRE(duel.gunner().target() == kEnemy);
                reloadCalls += duel.player().reloadTimer > 0 ? 1 : 0;
                const glm::vec3 origin = duel.player().origin;
                fallenCalls += !duel.player().grounded ||
                                       origin.z < kHighFloor + decide::kFloorOriginZ - kFloorError
                                   ? 1
                                   : 0;
                if (!follow::moves(duel.cmd)) {
                    continue;
                }
                ++movingCalls;
                const float along = follow::wishDirection(duel.cmd).y;
                southCalls += along < -kAcross ? 1 : 0;
                northCalls += along > kAcross ? 1 : 0;
                // The look-ahead gets past the edge, also with the box of the player around it.
                const float reach = (kStrafeLookAhead * std::abs(along)) - kPlayerMaxs.x - 1.0f;
                const bool isAtSouthDrop = row.hasSouthDrop && origin.y - row.south <= reach;
                const bool isAtNorthDrop = row.hasNorthDrop && row.north - origin.y <= reach;
                callsTowardDrop +=
                    (isAtSouthDrop && along < -kAcross) || (isAtNorthDrop && along > kAcross) ? 1
                                                                                              : 0;
            }
            REQUIRE(reloadCalls > 0);
        }
        CHECK(fallenCalls == 0);
        CHECK(callsTowardDrop == 0);
        if (row.hasSouthDrop && row.hasNorthDrop) {
            CHECK(movingCalls == 0);
            continue;
        }
        CHECK((row.hasSouthDrop || southCalls > 0));
        CHECK((row.hasNorthDrop || northCalls > 0));
    }
}

// Criterion R11, owner answer 5. The row is a copy that the Gunner alone reads. The world keeps its
// base weapon.
TEST_CASE("footwork: a weapon at kStopSpreadMove fires while it strafes and one above it stands") {
    constexpr int kRunCalls = 20 * kTickRate;

    SUBCASE("at the limit") {
        Rig rig(1);
        rig.row.spreadMove = kStopSpreadMove;
        rig.seen = {kEnemy};
        rig.loopStill(kEnemy, rig.level.reactionTicks + 1);
        REQUIRE(rig.gunner.target() == kEnemy);
        StrafeRuns runs;
        int wrongCalls = 0;
        int movingFireCalls = 0;
        int fastShots = 0;
        for (int call = 0; call < kRunCalls; ++call) {
            rig.loop(kEnemy);
            wrongCalls += rig.footwork == Footwork::Strafe && isStrafe(rig.cmd) ? 0 : 1;
            movingFireCalls += holds(rig.cmd, kButtonFire) && follow::moves(rig.cmd) ? 1 : 0;
            runs.add(rig.cmd.right);
            const bool isFast = speedOf(playerOf(rig.world, kBot)) > kSpreadSpeedMin;
            fastShots += hasFired(rig.world, kBot) && isFast ? 1 : 0;
        }
        CHECK(wrongCalls == 0);
        CHECK(movingFireCalls > 0);
        CHECK(fastShots > 0);
        checkRuns(runs);
    }

    SUBCASE("the next number above the limit") {
        Rig rig(1);
        rig.row.spreadMove = std::nextafter(kStopSpreadMove, 1.0f);
        rig.seen = {kEnemy};
        rig.loopStill(kEnemy, rig.level.reactionTicks + 1);
        REQUIRE(rig.gunner.target() == kEnemy);
        int wrongCalls = 0;
        int fireCalls = 0;
        for (int call = 0; call < 2 * kTickRate; ++call) {
            rig.loop(kEnemy);
            wrongCalls += rig.footwork == Footwork::Stand && !follow::moves(rig.cmd) ? 0 : 1;
            fireCalls += holds(rig.cmd, kButtonFire) ? 1 : 0;
        }
        CHECK(wrongCalls == 0);
        CHECK(fireCalls > 0);
    }
}

// The table of "Footwork" in plan.md, night choice 12. Each row changes the state of a Gunner that
// has its target, and reads the next `plan`.
TEST_CASE("footwork: plan gives Goal or Stand or Strafe by the fight and the reload and the row") {
    constexpr float kHigh = 150.0f; // over the floor, for more than one tick of a fall
    struct Row {
        const char *name;
        bool isLight; // `spreadMove` is kStopSpreadMove
        int fightSlot;
        bool isEmpty; // a reload starts
        bool isReloading;
        bool isInAir;
        Footwork footwork;
    };
    const std::vector<Row> rows{
        {"base in a fight", false, kEnemy, false, false, false, Footwork::Stand},
        {"base with another goal", false, kNoFight, false, false, false, Footwork::Stand},
        {"base in a reload", false, kEnemy, false, true, false, Footwork::Strafe},
        {"base at the start of a reload", false, kEnemy, true, false, false, Footwork::Strafe},
        {"base in a reload with another goal", false, kNoFight, false, true, false, Footwork::Goal},
        {"base in a reload in the air", false, kEnemy, false, true, true, Footwork::Goal},
        {"light in a fight", true, kEnemy, false, false, false, Footwork::Strafe},
        {"light in a reload", true, kEnemy, false, true, false, Footwork::Strafe},
        {"light with another goal", true, kNoFight, false, false, false, Footwork::Goal},
        {"light in the air", true, kEnemy, false, false, true, Footwork::Goal},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        Rig rig(1);
        if (row.isLight) {
            rig.row.spreadMove = kStopSpreadMove;
        }
        rig.seen = {kEnemy};
        rig.loopStill(row.fightSlot, rig.level.reactionTicks + 1);
        shots::editPlayer(rig.world, kBot, [&row](PlayerState &player) {
            player.magazine[0] = row.isEmpty ? 0 : player.magazine[0];
            player.reloadTimer = row.isReloading ? shots::baseRow().reloadTicks : 0;
            player.origin.z += row.isInAir ? kHigh : 0.0f;
            player.grounded = !row.isInAir;
        });
        rig.loopStill(row.fightSlot);
        REQUIRE(playerOf(rig.world, kBot).grounded == !row.isInAir);
        REQUIRE(rig.gunner.target() == kEnemy);
        CHECK(rig.footwork == row.footwork);
    }
}

// Criterion R12, decision 394. The human walks north at the bot, and the enemy stands east of the
// bot. So a way out of the strip goes along X, and a strafe goes along Y.
TEST_CASE("footwork: a bot in a fight steps out of the way of the human") {
    constexpr glm::vec3 kSpot{0.0f, 0.0f, decide::kFloorOriginZ};
    constexpr glm::vec3 kEastOfIt{320.0f, 0.0f, decide::kFloorOriginZ};
    constexpr glm::vec3 kSouthOfIt{0.0f, -224.0f, decide::kFloorOriginZ};
    // Where the human starts to walk, at full speed: the bot is inside its strip from then on.
    constexpr glm::vec3 kBehind{0.0f, -100.0f, 0.0f};
    constexpr float kNorthYaw = 90.0f;
    constexpr int kRunCalls = 5 * kTickRate;
    constexpr float kAcross = 0.9f;      // of the wish direction
    constexpr float kInsideStrip = 5.0f; // units, away from every border of the strip
    constexpr float kWalkSpeed = 100.0f; // a human that surely walks
    const float halfBox = kPlayerMaxs.x;
    const float reach = (kYieldStripWidth * 0.5f) + halfBox;

    for (const bool hasReload : {false, true}) {
        CAPTURE(hasReload);
        Duel duel(openField(), decide::plainConfig(2), kDifficulty, kEscort, kHuman);
        senses::placeLooking(duel.world, kHuman, kSouthOfIt, kNorthYaw);
        duel.putBot(kSpot, {.yaw = decide::kEast, .pitch = 0.0f});
        duel.show(kEnemy, kEastOfIt);
        duel.loop();
        REQUIRE(duel.sees(kEnemy));
        loopToFight(duel);
        for (int call = 0; call < kTickRate; ++call) {
            duel.loop();
        }
        REQUIRE(duel.player().magazine[0] < shots::baseRow().magazine); // the bot shoots
        duel.hasReload = hasReload;
        duel.hasRefill = !hasReload;
        follow::put(duel.world, kHuman, duel.player().origin + kBehind,
                    {0.0f, MoveTuning{}.maxSpeed, 0.0f});

        int stripCalls = 0;
        int wrongWays = 0; // in the strip with no movement across the way of the human
        int movingFire = 0;
        int shotsAfter = 0; // after the human has passed
        float topShotSpeed = 0.0f;
        bool hasPassed = false;
        for (int call = 0; call < kRunCalls; ++call) {
            duel.prepare();
            players::Commands cmds = duel.cmdsWith(duel.cmd);
            senses::cmdOf(cmds, kHuman) = players::forwardCmd(kNorthYaw);
            duel.loopWith(cmds);
            const PlayerState &human = playerOf(duel.world, kHuman);
            const glm::vec3 offset = duel.player().origin - human.origin;
            const bool isInStrip =
                speedOf(human) > kWalkSpeed && std::abs(offset.x) < reach - kInsideStrip &&
                offset.y > kInsideStrip && offset.y < kYieldStripLength + halfBox - kInsideStrip;
            if (isInStrip) {
                ++stripCalls;
                const float across = std::abs(follow::wishDirection(duel.cmd).x);
                wrongWays += across < kAcross ? 1 : 0;
            }
            movingFire += follow::moves(duel.cmd) && holds(duel.cmd, kButtonFire) ? 1 : 0;
            hasPassed = hasPassed || offset.y < -2.0f * halfBox;
            if (hasFired(duel.world, kEscort)) {
                shotsAfter += hasPassed ? 1 : 0;
                topShotSpeed = std::max(topShotSpeed, speedOf(duel.player()));
            }
        }
        CHECK(stripCalls > 0);
        CHECK(wrongWays == 0);
        CHECK(movingFire == 0);
        CHECK(topShotSpeed <= kSpreadSpeedMin);
        if (!hasReload) {
            CHECK(hasPassed);
            CHECK(shotsAfter > 0);
        }
    }
}
