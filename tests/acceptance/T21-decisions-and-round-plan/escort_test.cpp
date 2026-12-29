#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/bot_team.h"
#include "bots/nav_graph.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include "decide.h"

#include <glm/glm.hpp>

#include <algorithm>

using namespace p341;
using namespace decide;

namespace {

constexpr int kHuman = 0;
constexpr int kEscort = 1;
constexpr int kTeamSize = 2;

constexpr int kSettleTicks = 10 * kTickRate; // plan.md: 10 s after the stop
constexpr int kHoldTicks = 2 * kTickRate;    // the time in which the escort must hold
constexpr int kFirstWalkTicks = 2 * kTickRate;
constexpr int kSecondWalkTicks = kTickRate + (kTickRate / 2);

constexpr glm::vec3 kHumanSpot{-640.0f, 0.0f, kFloorOriginZ};
constexpr glm::vec3 kEscortSpot{-640.0f, 128.0f, kFloorOriginZ}; // inside kEscortDistance

// One run of the human and its escort. The human gets the command of the test, the escort the
// command of its last think. Every call is checked against the rules that hold on every call.
struct Run {
    Stage &stage;
    players::Commands cmds;
    int movesInside = 0;    // calls with the human inside kEscortDistance and a command that moves
    int wrongDecisions = 0; // decision calls after which the goal is not Follow of the human
    int decisions = 0;
    int movingCalls = 0;     // of the last phase
    float largestGap = 0.0f; // of the last phase

    explicit Run(Stage &newStage) : stage(newStage), cmds(senses::holdStill(newStage.world)) {}

    float gap() const { return senses::distanceBetween(stage.world, kEscort, kHuman); }

    // One loop. A walking human holds forward to the east.
    void step(bool isHumanWalking) {
        if (isHumanWalking) {
            senses::cmdOf(cmds, kHuman) = players::forwardCmd(kEast);
        }
        cmds = loop(stage, cmds);
        const UserCmd &cmd = senses::cmdOf(cmds, kEscort);
        if (gap() <= kEscortDistance && !isStill(cmd)) {
            ++movesInside;
        }
        if (isDecisionCall(stage.world, kEscort)) {
            ++decisions;
            const BotGoal wanted{GoalKind::Follow, playerOf(stage.world, kHuman).origin, kHuman};
            wrongDecisions += isSame(stage.squad.bot(kEscort).goal(), wanted) ? 0 : 1;
        }
        movingCalls += follow::moves(cmd) ? 1 : 0;
        largestGap = std::max(largestGap, gap());
    }

    void walk(int ticks) {
        movingCalls = 0;
        largestGap = 0.0f;
        for (int i = 0; i < ticks; ++i) {
            step(true);
        }
    }

    // The human stops. First it comes to rest. Then the escort has the rest of kSettleTicks to get
    // inside kEscortDistance. False when it does not.
    bool settle() {
        int ticks = 0;
        for (; ticks < kTickRate && !isAtRest(playerOf(stage.world, kHuman)); ++ticks) {
            step(false);
        }
        REQUIRE(isAtRest(playerOf(stage.world, kHuman)));
        for (; ticks < kSettleTicks && gap() > kEscortDistance; ++ticks) {
            step(false);
        }
        return gap() <= kEscortDistance;
    }

    // The calls of kHoldTicks in which the escort is outside kEscortDistance or gives a command
    // that moves.
    int brokenHoldCalls() {
        int broken = 0;
        for (int i = 0; i < kHoldTicks; ++i) {
            step(false);
            const bool isHeld = gap() <= kEscortDistance && isStill(senses::cmdOf(cmds, kEscort));
            broken += isHeld ? 0 : 1;
        }
        return broken;
    }
};

} // namespace

// Criterion A5 (PLAN 9, owner answers 2, 3 and 9). The field has no zone and no lane, and the
// enemies stand behind their screen, so Follow is the best goal of the escort in every call.
TEST_CASE("escort: the escort follows the human and holds inside kEscortDistance") {
    Stage stage({.spawns = kTeamSize}, plainConfig(kTeamSize), kHuman);
    REQUIRE(stage.squad.team.escortSlot() == kEscort);
    senses::placeLooking(stage.world, kHuman, kHumanSpot, kEast);
    senses::placeLooking(stage.world, kEscort, kEscortSpot, kEast);
    REQUIRE(glm::distance(kHumanSpot, kEscortSpot) <= kEscortDistance);
    Run run(stage);

    SUBCASE("the human walks away and stops and walks again") {
        // The human walks east. The escort stays inside the distance at first and follows then.
        run.walk(kFirstWalkTicks);
        REQUIRE(run.largestGap > kEscortDistance);
        REQUIRE(glm::distance(playerOf(stage.world, kHuman).origin, kEscortSpot) >
                2.0f * kEscortDistance);
        CHECK(run.movingCalls > 0);

        // The human stops. Within 10 s the escort is inside the distance, and then it holds.
        CHECK(run.settle());
        CHECK(run.brokenHoldCalls() == 0);
        CHECK(glm::distance(playerOf(stage.world, kEscort).origin, kEscortSpot) > kEscortDistance);

        // A new walk above the distance moves the escort again, and it holds again after it.
        const glm::vec3 heldAt = playerOf(stage.world, kEscort).origin;
        run.walk(kSecondWalkTicks);
        REQUIRE(run.largestGap > kEscortDistance);
        CHECK(run.movingCalls > 0);
        CHECK(run.settle());
        CHECK(run.brokenHoldCalls() == 0);
        CHECK(glm::distance(playerOf(stage.world, kEscort).origin, heldAt) > kNavCellSize);

        // On every call: no movement inside the distance, and after each decision the goal is
        // Follow with the origin of the human of that call.
        REQUIRE(run.decisions > 2 * (kFirstWalkTicks / kDecisionTicks));
        CHECK(run.wrongDecisions == 0);
        CHECK(run.movesInside == 0);
    }

    SUBCASE("the contrast: an escort that starts inside the distance does not move") {
        for (int i = 0; i < kHoldTicks; ++i) {
            run.step(false);
        }
        REQUIRE(run.decisions > 0);
        CHECK(run.wrongDecisions == 0);
        CHECK(run.movingCalls == 0);
        CHECK(run.movesInside == 0);
        const bool isOnItsSpot = playerOf(stage.world, kEscort).origin == kEscortSpot;
        CHECK(isOnItsSpot);
        checkGoal(stage.squad.bot(kEscort).goal(), {GoalKind::Follow, kHumanSpot, kHuman});
    }
}

// Criterion R5 (PLAN 9, owner answer 9). Five players of team A: the human of slot 0, the escort of
// slot 1 and three bots to place. Everybody stands on its spawn point behind the screen, so there
// is no contact, and the zone is locked.
TEST_CASE("escort: the lowest bot slot of the team of the human is the escort and has no lane") {
    constexpr int kFive = kMaxTeamSize;
    const Field field{.spawns = kFive, .hasZone = true, .hasLanes = true};

    SUBCASE("a human of slot 0") {
        Stage stage(field, zoneConfig(kFive, kNeverTicks), kHuman);
        const BotTeam &team = stage.squad.team;
        CHECK(team.humanSlot() == kHuman);
        CHECK(team.escortSlot() == kEscort);
        CHECK(team.lane(kHuman) == -1);
        CHECK(team.lane(kEscort) == -1);
        CHECK_FALSE(team.post(kEscort).has_value());
        // The slots 2 to 4 form a row for three bots.
        CHECK(rowIndex(roundPlanRows(kFive - 2), laneCounts(team, rounds::kTeamA)) >= 0);
        CHECK(lanesRiseWithSlot(team, rounds::kTeamA));
        for (int slot = kEscort + 1; slot < kFive; ++slot) {
            CAPTURE(slot);
            CHECK(team.lane(slot) >= 0);
        }

        int lanePostCalls = 0; // of the escort
        const auto loops = [&](int count) {
            for (int i = 0; i < count; ++i) {
                loopStill(stage);
                const GoalKind kind = stage.squad.bot(kEscort).goal().kind;
                lanePostCalls += kind == GoalKind::LanePost ? 1 : 0;
            }
        };

        // The human lives: the escort follows it. The contrast: the placed bots take their posts.
        loops(2 * kDecisionTicks);
        checkGoal(stage.squad.bot(kEscort).goal(),
                  {GoalKind::Follow, playerOf(stage.world, kHuman).origin, kHuman});
        for (int slot = kEscort + 1; slot < kFive; ++slot) {
            CAPTURE(slot);
            CHECK(stage.squad.bot(slot).goal().kind == GoalKind::LanePost);
        }

        // The human dies. The escort stays the escort, with no lane and no post. Follow does not
        // score, so the locked zone is its best goal from its next decision on.
        players::kill(stage.world, kHuman);
        loops(kDecisionTicks);
        CHECK(team.escortSlot() == kEscort);
        CHECK(team.lane(kEscort) == -1);
        checkGoal(stage.squad.bot(kEscort).goal(), {GoalKind::Zone, kZoneCentre, -1});
        loops(2 * kDecisionTicks);
        CHECK(stage.squad.bot(kEscort).goal().kind == GoalKind::Zone);
        CHECK(lanePostCalls == 0);
    }

    SUBCASE("no human") {
        Stage stage(field, zoneConfig(kFive, kNeverTicks));
        const BotTeam &team = stage.squad.team;
        CHECK(team.humanSlot() == -1);
        CHECK(team.escortSlot() == -1);
        CHECK(rowIndex(roundPlanRows(kFive), laneCounts(team, rounds::kTeamA)) >= 0);
        CHECK(placesOnly(team, rounds::kTeamA, kFive));
    }
}
