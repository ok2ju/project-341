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

#include <cstdint>
#include <optional>

using namespace p341;
using namespace decide;

namespace {

constexpr int kBot = 0;
constexpr int kEnemy = 5;

// A view that is not the one of an empty command or of a spawn point.
constexpr float kYaw = 37.0f;
constexpr float kPitch = -11.0f;

constexpr glm::vec3 kOpenSpot{-640.0f, 0.0f, kFloorOriginZ}; // east of the west screen

const Field kLaneField{.spawns = 1, .hasZone = true, .hasLanes = true};

// True when the command has the view of the player in the state.
bool keepsView(const World &world, const UserCmd &cmd, int slot) {
    const PlayerState &player = playerOf(world, slot);
    return cmd.yaw == player.yaw && cmd.pitch == player.pitch;
}

} // namespace

// Criterion R9 (owner answer 2). Each loop puts the command of the think into the next tick.
TEST_CASE(
    "command: a bot walks to its claimed node and keeps its view and stands for Fight and Hold") {
    SUBCASE("LanePost: the bot reaches its claimed node inside 30 s") {
        constexpr int kMostLoops = 30 * kTickRate; // plan.md
        Stage stage(kLaneField, zoneConfig(1, kNeverTicks));
        senses::look(stage.world, kBot, kYaw, kPitch);
        const glm::vec3 start = playerOf(stage.world, kBot).origin;

        players::Commands cmds = senses::holdStill(stage.world);
        int viewFaults = 0;
        bool hasReached = false;
        for (int call = 0; call < kMostLoops && !hasReached; ++call) {
            cmds = loop(stage, cmds);
            viewFaults += keepsView(stage.world, senses::cmdOf(cmds, kBot), kBot) ? 0 : 1;
            const int claim = stage.squad.team.claim(kBot);
            hasReached = stage.squad.bot(kBot).goal().kind == GoalKind::LanePost &&
                         nav::isNode(stage.graph, claim) &&
                         glm::distance(playerOf(stage.world, kBot).origin,
                                       nav::originOf(stage.graph, claim)) <= kNavCellSize;
        }
        const std::optional<glm::vec3> post = stage.squad.team.post(kBot);
        REQUIRE(post.has_value());
        // The fixture: the post is far from the spawn point, so the bot had to walk.
        REQUIRE(glm::distance(start, *post) > 4.0f * kNavCellSize);
        CHECK(hasReached);
        checkGoal(stage.squad.bot(kBot).goal(), {GoalKind::LanePost, *post, -1});
        // The claim is the node nearest to the post: no other bot claims a node.
        const int claim = stage.squad.team.claim(kBot);
        REQUIRE(nav::isNode(stage.graph, claim));
        const int nearest = nearestNavNode(stage.graph, *post);
        CHECK(glm::distance(nav::originOf(stage.graph, claim), *post) ==
              glm::distance(nav::originOf(stage.graph, nearest), *post));
        CHECK(viewFaults == 0);
        CHECK(playerOf(stage.world, kBot).yaw == kYaw);
        CHECK(playerOf(stage.world, kBot).pitch == kPitch);
        CHECK(stage.squad.bot(kBot).stuckEvents() == 0);
    }

    SUBCASE("Fight: a walking bot gives no movement from the decision for Fight on") {
        constexpr float kEnemyAhead = 8.0f * kNavCellSize;
        // The enemy comes into view between the first and the second decision of the bot.
        const std::uint64_t showTick =
            static_cast<std::uint64_t>(kDecisionTicks + (kDecisionTicks / 2));
        Stage stage(kLaneField, zoneConfig(1, kNeverTicks));
        senses::placeLooking(stage.world, kBot, kOpenSpot, kEast);

        players::Commands cmds = senses::holdStill(stage.world);
        int movingCalls = 0;
        int viewFaults = 0;
        while (stage.world.state().tick < showTick) {
            cmds = loop(stage, cmds);
            movingCalls += follow::moves(senses::cmdOf(cmds, kBot)) ? 1 : 0;
            viewFaults += keepsView(stage.world, senses::cmdOf(cmds, kBot), kBot) ? 0 : 1;
        }
        // The bot walks to its post.
        REQUIRE(stage.squad.bot(kBot).goal().kind == GoalKind::LanePost);
        REQUIRE(movingCalls > 0);

        players::placeOnGround(stage.world, kEnemy,
                               playerOf(stage.world, kBot).origin +
                                   glm::vec3(kEnemyAhead, 0.0f, 0.0f));
        do {
            cmds = loop(stage, cmds);
            viewFaults += keepsView(stage.world, senses::cmdOf(cmds, kBot), kBot) ? 0 : 1;
        } while (!isDecisionCall(stage.world, kBot));
        REQUIRE(senses::seesNow(stage.world, stage.squad.bot(kBot), kEnemy));
        checkGoal(stage.squad.bot(kBot).goal(),
                  {GoalKind::Fight, playerOf(stage.world, kEnemy).origin, kEnemy});

        // From the command of that call on.
        int brokenCalls = isStill(senses::cmdOf(cmds, kBot)) ? 0 : 1;
        int fightCalls = 0;
        for (int call = 0; call < 2 * kDecisionTicks; ++call) {
            cmds = loop(stage, cmds);
            brokenCalls += isStill(senses::cmdOf(cmds, kBot)) ? 0 : 1;
            viewFaults += keepsView(stage.world, senses::cmdOf(cmds, kBot), kBot) ? 0 : 1;
            fightCalls += stage.squad.bot(kBot).goal().kind == GoalKind::Fight ? 1 : 0;
        }
        REQUIRE(senses::seesNow(stage.world, stage.squad.bot(kBot), kEnemy));
        CHECK(fightCalls == 2 * kDecisionTicks);
        CHECK(brokenCalls == 0);
        CHECK(viewFaults == 0);
    }

    SUBCASE("Hold: no movement") {
        Stage stage({.spawns = 1}, plainConfig(1));
        senses::placeLooking(stage.world, kBot, kOpenSpot, kYaw, kPitch);

        players::Commands cmds = senses::holdStill(stage.world);
        int brokenCalls = 0;
        int viewFaults = 0;
        for (int call = 0; call < 3 * kDecisionTicks; ++call) {
            cmds = loop(stage, cmds);
            brokenCalls += isStill(senses::cmdOf(cmds, kBot)) ? 0 : 1;
            viewFaults += keepsView(stage.world, senses::cmdOf(cmds, kBot), kBot) ? 0 : 1;
        }
        // The bot has decided: its target and its claim are where the test put it.
        checkGoal(stage.squad.bot(kBot).goal(), {GoalKind::Hold, kOpenSpot, -1});
        CHECK(stage.squad.team.claim(kBot) == nearestNavNode(stage.graph, kOpenSpot));
        CHECK(brokenCalls == 0);
        CHECK(viewFaults == 0);
        const bool isOnItsSpot = playerOf(stage.world, kBot).origin == kOpenSpot;
        CHECK(isOnItsSpot);
        CHECK(playerOf(stage.world, kBot).yaw == kYaw);
        CHECK(playerOf(stage.world, kBot).pitch == kPitch);
    }
}

// Criterion R10 (ADR 9 rule 3). Two worlds, two teams and two sets of bots with one seed. The bots
// walk, and the zone unlocks in the run.
TEST_CASE("repeat: two teams with equal seeds and equal calls show equal goals and claims") {
    constexpr int kTeamSize = 3;
    constexpr int kRunTicks = 10 * kTickRate; // plan.md: 10 s
    const Field field{.spawns = kTeamSize, .hasZone = true, .hasLanes = true};
    const MatchConfig config = zoneConfig(kTeamSize, 2 * kTickRate);
    Stage first(field, config);
    Stage second(field, config);

    players::Commands firstCmds = senses::holdStill(first.world);
    players::Commands secondCmds = senses::holdStill(second.world);
    int unequalCalls = 0;
    int claimCalls = 0;
    int movingCalls = 0;
    unsigned kinds = 0; // one bit for each goal kind that a bot showed
    for (int call = 0; call < kRunTicks; ++call) {
        firstCmds = loop(first, firstCmds);
        secondCmds = loop(second, secondCmds);
        for (int slot = 0; slot < kTeamSize; ++slot) {
            const BotGoal goal = first.squad.bot(slot).goal();
            const int claim = first.squad.team.claim(slot);
            const bool isEqual = isSame(goal, second.squad.bot(slot).goal()) &&
                                 claim == second.squad.team.claim(slot);
            unequalCalls += isEqual ? 0 : 1;
            claimCalls += claim != -1 ? 1 : 0;
            movingCalls += follow::moves(senses::cmdOf(firstCmds, slot)) ? 1 : 0;
            kinds |= 1U << static_cast<unsigned>(goal.kind);
        }
    }
    CHECK(unequalCalls == 0);
    CHECK(first.world.hash() == second.world.hash());
    // The run is not an empty one: a goal other than the Hold of the round start, claims, and
    // bots that walk.
    CHECK(kinds != 1U << static_cast<unsigned>(GoalKind::Hold));
    CHECK(claimCalls > 0);
    CHECK(movingCalls > 0);
}
