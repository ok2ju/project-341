#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/gunner.h"
#include "bots/nav_graph.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/view.h"
#include "sim/world_state.h"

#include "gunfight.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

using namespace p341;
using namespace gunfight;

namespace {

constexpr int kDifficulty = decide::kDifficulty;
constexpr int kEscort = 1; // the lowest bot slot when the human is slot 0
constexpr int kHuman = 0;

constexpr float kViewTolerance = 0.1f; // degrees, plan.md: a settled view
constexpr float kContrast = 30.0f;     // degrees, the least turn from the start view of a row
constexpr int kSettleCalls = 2 * kTickRate;

// The point that a bot looks at above a remembered position (plan.md, View, line 2).
glm::vec3 atEyeHeight(glm::vec3 origin) { return origin + glm::vec3(0.0f, 0.0f, kEyeHeight); }

// The view of the last command is `wanted`, and `start` was another one.
void checkSettled(const Duel &duel, ViewAngles start, ViewAngles wanted) {
    const std::string cmdView = text(viewOf(duel.cmd));
    const std::string wantedView = text(wanted);
    CAPTURE(cmdView);
    CAPTURE(wantedView);
    REQUIRE(turnSize(start, wanted) > kContrast);
    CHECK(turnSize(viewOf(duel.cmd), wanted) <= kViewTolerance);
}

} // namespace

// Criterion A1. Each turn goes from the view of the player in the state to the view of the command.
TEST_CASE("turn: a view turns the short way by at most the turn speed of the difficulty") {
    constexpr int kRunCalls = 3 * kTickRate;
    constexpr float kRadius = 256.0f;
    constexpr int kFewestFullTurns = 2;
    const auto spotAt = [](float yaw) { return kBotSpot + (viewForward(yaw, 0.0f) * kRadius); };
    struct Row {
        const char *name;
        float viewYaw;
        float enemyYaw; // from the bot
        bool isHeard;   // the enemy stands out of view and fires once
    };
    const std::vector<Row> rows{
        {"50 degrees to the right", 50.0f, 0.0f, false},
        {"50 degrees to the left", -50.0f, 0.0f, false},
        {"from yaw 170 to yaw -170", 170.0f, -170.0f, false},
        {"a sound behind the bot", 170.0f, 0.0f, true},
    };
    for (int difficulty = kMinDifficulty; difficulty <= kMaxDifficulty; ++difficulty) {
        CAPTURE(difficulty);
        const float limit = difficultyRow(difficulty).turnSpeed * kTickSeconds;
        CAPTURE(limit);
        for (const Row &row : rows) {
            CAPTURE(row.name);
            Duel duel(openField(), decide::plainConfig(1), difficulty);
            duel.putBot(kBotSpot, {.yaw = row.viewYaw, .pitch = 0.0f});
            duel.show(kEnemy, spotAt(row.enemyYaw));
            if (row.isHeard) {
                duel.loopWith(
                    senses::holdStillBut(duel.world, kEnemy, shots::fireAlong(row.enemyYaw)));
                REQUIRE(senses::hearsNow(duel.world, duel.bot, kEnemy));
            } else {
                duel.loopStill();
                REQUIRE(duel.sees(kEnemy));
            }

            float largestTurn = 0.0f;
            int wrongTurns = 0; // not the full limit, or not the whole way when it is shorter
            int wrongWays = 0;  // the turn does not lead to the wanted view
            int wrongPitches = 0;
            int fullTurns = 0;
            bool hasArrived = false;
            for (int call = 0; call < kRunCalls; ++call) {
                const ViewAngles from = viewOf(duel.player());
                const ViewAngles to = viewOf(duel.cmd);
                const ViewAngles wanted = duel.gunner().wantedView();
                const float way = turnSize(from, wanted);
                const float turn = turnSize(from, to);
                largestTurn = std::max(largestTurn, turn);
                wrongTurns += std::abs(turn - std::min(way, limit)) > kAngleTolerance ? 1 : 0;
                wrongWays +=
                    turnSize(to, wanted) > std::max(way - limit, 0.0f) + (2.0f * kAngleTolerance)
                        ? 1
                        : 0;
                wrongPitches += std::abs(to.pitch) > kMaxPitch ? 1 : 0;
                fullTurns += way > limit + kAngleTolerance ? 1 : 0;
                hasArrived = hasArrived || (fullTurns > 0 && way <= limit);
                duel.loop();
            }
            CHECK(largestTurn <= limit + kAngleTolerance);
            CHECK(wrongTurns == 0);
            CHECK(wrongWays == 0);
            CHECK(wrongPitches == 0);
            // The wanted view was farther away than one turn, and the bot got there.
            CHECK(fullTurns >= kFewestFullTurns);
            CHECK(hasArrived);
        }
    }
}

// Criterion R2, owner answer 2, line 2 of "View". The bot turns and does not walk, and no enemy is
// visible while it turns.
TEST_CASE("view: with no visible enemy the bot looks at the newest remembered position") {
    constexpr ViewAngles kStart{.yaw = 180.0f, .pitch = 20.0f};
    constexpr glm::vec3 kNorthEast{128.0f, 160.0f, decide::kFloorOriginZ};
    constexpr glm::vec3 kSouthEast{128.0f, -160.0f, decide::kFloorOriginZ};
    struct Row {
        const char *name;
        std::vector<std::vector<int>> sounds; // the slots that fire in each tick
        int wanted;
    };
    const std::vector<Row> rows{
        {"one sound", {{kEnemy}}, kEnemy},
        {"the higher slot is newer", {{kEnemy}, {kEnemy2}}, kEnemy2},
        {"the lower slot is newer", {{kEnemy2}, {kEnemy}}, kEnemy},
        {"two sounds in one tick", {{kEnemy, kEnemy2}}, kEnemy},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        Duel duel(openField(), decide::plainConfig(2), kDifficulty);
        duel.putBot(kBotSpot, kStart);
        duel.show(kEnemy, kNorthEast);
        duel.show(kEnemy2, kSouthEast);
        for (const std::vector<int> &shooters : row.sounds) {
            players::Commands cmds = senses::holdStill(duel.world);
            for (const int shooter : shooters) {
                senses::cmdOf(cmds, shooter) = shots::fireAlong(decide::kEast);
            }
            duel.loopWith(cmds);
        }
        REQUIRE(senses::hearsNow(duel.world, duel.bot, row.wanted));
        const glm::vec3 position = senses::beliefAbout(duel.bot, row.wanted)->position;
        duel.hide(kEnemy);
        duel.hide(kEnemy2);
        duel.loopTurning(kSettleCalls);
        // The belief is the one of the sound: the bot saw nothing since then.
        const std::optional<Belief> belief = senses::beliefAbout(duel.bot, row.wanted);
        REQUIRE(belief.has_value());
        REQUIRE(belief->position == position);
        checkSettled(duel, kStart, viewTo(duel.player(), atEyeHeight(position)));
    }

    SUBCASE("an enemy that the bot saw and lost") {
        constexpr ViewAngles kAside{.yaw = 50.0f, .pitch = 0.0f};
        Duel duel(openField(), decide::plainConfig(1), kDifficulty);
        meet(duel, kAside);
        duel.hide(kEnemy);
        duel.loopTurning(kSettleCalls);
        REQUIRE_FALSE(duel.sees(kEnemy));
        checkSettled(duel, kAside, viewTo(duel.player(), atEyeHeight(kEnemySpot)));
    }

    // "A point less than 1 unit away horizontally keeps the view" (plan.md, View).
    SUBCASE("a remembered position on the spot of the bot keeps the view") {
        constexpr ViewAngles kAside{.yaw = 50.0f, .pitch = 20.0f};
        constexpr float kInside = 0.5f; // units, under the 1 unit of plan.md
        constexpr float kOutside = 2.0f;
        for (const float distance : {kInside, kOutside}) {
            CAPTURE(distance);
            Duel duel(openField(), decide::plainConfig(1), kDifficulty);
            meet(duel);
            duel.hide(kEnemy);
            duel.putBot(kEnemySpot - glm::vec3(0.0f, distance, 0.0f), kAside);
            duel.loopStill();
            REQUIRE_FALSE(duel.sees(kEnemy));
            REQUIRE(senses::beliefAbout(duel.bot, kEnemy).has_value());
            const bool hasTurned = turnSize(viewOf(duel.cmd), kAside) > kAngleTolerance;
            CHECK(hasTurned == (distance == kOutside));
        }
    }
}

// Criterion R2, line 3. The way leads straight to the east: the spot of the bot and the zone centre
// stand on one row of nodes. The bot is the escort of a dead human, so it has no lane: the target
// of lane 1 is the zone, and the view to it (line 5) would look like the view of the walk.
TEST_CASE("view: a bot that walks with no belief looks where it walks and walks straight") {
    constexpr ViewAngles kStart{.yaw = 90.0f, .pitch = 20.0f};
    constexpr ViewAngles kWay{.yaw = decide::kEast, .pitch = 0.0f};
    constexpr glm::vec2 kWayDirection{1.0f, 0.0f};
    constexpr glm::vec3 kStartSpot{-640.0f, 0.0f, decide::kFloorOriginZ};
    constexpr float kDirectionError = 0.01f; // under one turn of the view in one call
    constexpr float kSpeedError = 1.0f;
    constexpr float kEndX = -64.0f; // before the goal: at full speed the bot slides past its node
    constexpr int kMostCalls = 3 * kTickRate;

    const Place field(decide::fieldMap({.spawns = 2, .hasZone = true, .hasClosedSpawn = true}));
    Duel duel(field, decide::zoneConfig(2, decide::kNeverTicks), kDifficulty, kEscort, kHuman);
    REQUIRE(duel.team.escortSlot() == kEscort);
    REQUIRE(duel.team.lane(kEscort) == -1);
    players::kill(duel.world, kHuman);
    duel.putBot(kStartSpot, kStart);
    float topSpeed = 0.0f;
    int wrongDirections = 0;
    int turningCalls = 0; // moving calls before the view has settled
    int settledCalls = 0;
    int lostCalls = 0; // moving calls with another view after that
    for (int call = 0; call < kMostCalls && duel.player().origin.x < kEndX; ++call) {
        duel.loop();
        REQUIRE(duel.bot.beliefs().empty());
        topSpeed = std::max(topSpeed, speedOf(duel.player()));
        if (!follow::moves(duel.cmd)) {
            continue;
        }
        const glm::vec2 direction = follow::wishDirection(duel.cmd);
        wrongDirections += glm::distance(direction, kWayDirection) > kDirectionError ? 1 : 0;
        if (turnSize(viewOf(duel.cmd), kWay) <= kViewTolerance) {
            ++settledCalls;
        } else if (settledCalls == 0) {
            ++turningCalls;
        } else {
            ++lostCalls;
        }
    }
    REQUIRE(duel.bot.goal().kind == GoalKind::Zone);
    CHECK(duel.player().origin.x >= kEndX);
    CHECK(wrongDirections == 0);
    CHECK(turningCalls > 1);
    CHECK(settledCalls > kTickRate / 2);
    CHECK(lostCalls == 0);
    CHECK(topSpeed >= MoveTuning{}.maxSpeed - kSpeedError);
}

// Criterion R2, line 4. The field has lanes and a zone, and the escort has no lane.
TEST_CASE("view: the escort that stands looks where the human looks") {
    constexpr ViewAngles kStart{.yaw = -60.0f, .pitch = 10.0f};
    constexpr ViewAngles kHumanView{.yaw = 120.0f, .pitch = -20.0f};
    constexpr glm::vec3 kHumanSpot{-640.0f, 0.0f, decide::kFloorOriginZ};
    constexpr glm::vec3 kEscortSpot{-512.0f, 0.0f, decide::kFloorOriginZ};
    static_assert(kEscortSpot.x - kHumanSpot.x < kEscortDistance);

    Duel duel(laneField(), decide::zoneConfig(2, decide::kNeverTicks), kDifficulty, kEscort,
              kHuman);
    REQUIRE(duel.team.escortSlot() == kEscort);
    REQUIRE(duel.team.lane(kEscort) == -1);
    CHECK_FALSE(duel.team.laneTarget(duel.place.map, kEscort).has_value());
    senses::placeLooking(duel.world, kHuman, kHumanSpot, kHumanView.yaw, kHumanView.pitch);
    duel.putBot(kEscortSpot, kStart);
    int movingCalls = 0;
    for (int call = 0; call < kSettleCalls; ++call) {
        duel.loop();
        movingCalls += follow::moves(duel.cmd) ? 1 : 0;
    }
    REQUIRE(duel.bot.goal().kind == GoalKind::Follow);
    REQUIRE(duel.bot.beliefs().empty());
    CHECK(movingCalls == 0);
    checkSettled(duel, kStart, kHumanView);
}

// Criterion R2, line 5. The bot stands on the node that it claims for its post, so it never walks.
TEST_CASE("view: a bot that stands on its post looks at the target of its lane") {
    constexpr float kEyeOverFloor = kEyeHeight - kPlayerMins.z;
    constexpr float kTurnedAway = 120.0f;
    Duel duel(laneField(), decide::zoneConfig(2, decide::kNeverTicks), kDifficulty);
    const std::optional<glm::vec3> post = duel.team.post(kBot);
    REQUIRE(post.has_value());
    const glm::vec3 target = decide::laneTarget(duel.team.lane(kBot));

    const std::optional<glm::vec3> laneTarget = duel.team.laneTarget(duel.place.map, kBot);
    REQUIRE(laneTarget.has_value());
    CHECK(glm::distance(*laneTarget, target) == 0.0f);
    for (const int other : {-1, kMaxPlayers, kEnemy}) {
        CAPTURE(other);
        CHECK_FALSE(duel.team.laneTarget(duel.place.map, other).has_value());
    }

    const NavGraph &graph = duel.place.graph;
    const glm::vec3 spot = nav::originOf(graph, nearestNavNode(graph, *post));
    duel.putBot(spot, {.yaw = 0.0f, .pitch = 0.0f});
    const glm::vec3 point = target + glm::vec3(0.0f, 0.0f, kEyeOverFloor);
    const ViewAngles start{
        .yaw = wrapped(viewTo(duel.player(), point).yaw + kTurnedAway),
        .pitch = 20.0f,
    };
    duel.putBot(spot, start);
    int movingCalls = 0;
    for (int call = 0; call < kSettleCalls; ++call) {
        duel.loop();
        movingCalls += follow::moves(duel.cmd) ? 1 : 0;
    }
    REQUIRE(duel.bot.goal().kind == GoalKind::LanePost);
    REQUIRE(duel.bot.beliefs().empty());
    CHECK(movingCalls == 0);
    checkSettled(duel, start, viewTo(duel.player(), point));
}

// Criterion R2, line 6. The field has no lane target. In the second row the human is dead, and its
// view is another one.
TEST_CASE("view: a bot that stands with nothing to look at keeps its view") {
    constexpr ViewAngles kStart{.yaw = 37.0f, .pitch = -11.0f};
    constexpr ViewAngles kHumanView{.yaw = 120.0f, .pitch = -20.0f};
    for (const bool hasDeadHuman : {false, true}) {
        CAPTURE(hasDeadHuman);
        const int slot = hasDeadHuman ? kEscort : kBot;
        Duel duel(openField(), decide::plainConfig(2), kDifficulty, slot,
                  hasDeadHuman ? kHuman : decide::kNoHuman);
        if (hasDeadHuman) {
            REQUIRE(duel.team.escortSlot() == kEscort);
            senses::placeLooking(duel.world, kHuman, kEnemySpot, kHumanView.yaw, kHumanView.pitch);
            players::kill(duel.world, kHuman);
        }
        duel.putBot(kBotSpot, kStart);
        int turnedCalls = 0;
        for (int call = 0; call < kSettleCalls; ++call) {
            duel.loop();
            turnedCalls += turnSize(viewOf(duel.cmd), kStart) > kAngleTolerance ? 1 : 0;
        }
        REQUIRE(duel.bot.goal().kind == GoalKind::Hold);
        CHECK(turnedCalls == 0);
        // The contrast: the same bot turns when it hears an enemy behind it.
        duel.show(kEnemy, kBotSpot - glm::vec3(256.0f, 0.0f, 0.0f));
        duel.loopWith(senses::holdStillBut(duel.world, kEnemy, shots::fireAlong(decide::kWest)));
        REQUIRE(senses::hearsNow(duel.world, duel.bot, kEnemy));
        CHECK(turnSize(viewOf(duel.cmd), kStart) > kAngleTolerance);
    }
}
