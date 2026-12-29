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

#include <span>
#include <vector>

using namespace p341;
using namespace decide;

namespace {

constexpr int kBot = 0;
constexpr int kMate = 1;
constexpr int kEnemy = 5;
constexpr int kSpareEnemy = 6;
constexpr int kTeamSize = 2;

struct RefusalRow {
    const char *name;
    bool hasReset;
    int slot;
    bool isKilled; // the player of the slot dies in the middle of the run
};

// The scene of the empty graph: the bot looks east, and its teammate hits the enemy behind it.
constexpr glm::vec3 kBotSpot{-512.0f, 0.0f, kFloorOriginZ};
constexpr glm::vec3 kMateSpot{-640.0f, 64.0f, kFloorOriginZ};
constexpr glm::vec3 kEnemySpot{-640.0f, -64.0f, kFloorOriginZ};

void arrangeFight(Stage &stage) {
    senses::placeLooking(stage.world, kBot, kBotSpot, kEast);
    senses::placeLooking(stage.world, kMate, kMateSpot, kEast);
    senses::placeLooking(stage.world, kEnemy, kEnemySpot, kEast);
    players::kill(stage.world, kSpareEnemy);
    hit(stage, kMate, kEnemy);
}

} // namespace

// Criterion R11, the bot. The zone is locked and no lane has a post. The contrast is the bot of
// slot 0: it takes Zone. The bot of the row thinks after it on every call. The dead player of the
// last row lives for the first half of the run: it takes Zone and claims a node, and both end with
// its death.
TEST_CASE("refusal: a bot with no player holds and gives no movement and does not fail") {
    const std::vector<RefusalRow> rows{
        {"no reset", false, -1, false}, // the slot is not read: the bot has none
        {"slot -1", true, -1, false},
        {"slot 10", true, kMaxPlayers, false},
        {"an inactive slot", true, kMaxTeamSize - 1, false},
        {"a dead player", true, kMate, true},
    };
    constexpr int kKillCall = kDecisionTicks + (kDecisionTicks / 2);

    for (const RefusalRow &row : rows) {
        CAPTURE(row.name);
        Ground ground({.spawns = kTeamSize, .hasZone = true, .hasClosedSpawn = true},
                      zoneConfig(kTeamSize, kNeverTicks));
        BotTeam team;
        team.reset(rounds::kTeamA, kDifficulty, kSeed, kNoHuman);
        Bot contrast;
        contrast.reset(kBot, kSeed);
        Bot bot;
        if (row.hasReset) {
            bot.reset(row.slot, kSeed);
        }

        int wrongCalls = 0;
        for (int call = 0; call < 3 * kDecisionTicks; ++call) {
            if (row.isKilled && call == kKillCall) {
                // The contrast inside the row: the living bot of this slot has decided.
                REQUIRE(bot.goal().kind == GoalKind::Zone);
                REQUIRE(team.claim(row.slot) != -1);
                players::kill(ground.world, row.slot);
            }
            ground.world.tick(senses::holdStill(ground.world));
            team.update(ground.world, ground.graph);
            static_cast<void>(contrast.think(ground.world, ground.graph, team));
            const UserCmd cmd = bot.think(ground.world, ground.graph, team);

            if (row.isKilled && call < kKillCall) {
                continue;
            }
            // The target is the origin of the player, or zero with no player. The player of an
            // inactive slot has the origin zero.
            const glm::vec3 target =
                row.isKilled ? playerOf(ground.world, row.slot).origin : glm::vec3(0.0f);
            const BotGoal goal = bot.goal();
            const bool isRight = isSame(goal, {GoalKind::Hold, target, -1}) && isStill(cmd) &&
                                 team.claim(row.slot) == -1;
            wrongCalls += isRight ? 0 : 1;
        }
        CHECK(wrongCalls == 0);
        CHECK(contrast.goal().kind == GoalKind::Zone);
    }
}

// Criterion R11, the empty graph. A teammate in a fight stands next to the bot. With the graph the
// bot helps it and claims a node. With an empty graph nothing but Hold scores on this field, which
// has no zone and no lane: no Help, no claim, no movement, on every call.
TEST_CASE("refusal: an empty NavGraph gives no Help and no claim and no post and no movement") {
    SUBCASE("the contrast: with the graph the bot helps and claims a node") {
        Stage stage({.spawns = kTeamSize}, plainConfig(kTeamSize));
        arrangeFight(stage);
        loopToFirstDecision(stage, kBot);
        REQUIRE(stage.squad.team.inFight(kMate));
        checkGoal(stage.squad.bot(kBot).goal(),
                  {GoalKind::Help, playerOf(stage.world, kMate).origin, kMate});
        CHECK(stage.squad.team.claim(kBot) != -1);
    }

    SUBCASE("an empty graph") {
        Stage stage({.spawns = kTeamSize}, plainConfig(kTeamSize), kNoHuman, kSeed, false);
        REQUIRE(stage.graph.nodes.empty());
        arrangeFight(stage);
        players::Commands cmds = senses::holdStill(stage.world);
        int wrongCalls = 0;
        while (stage.world.state().tick < 2 * firstDecisionTick(kBot)) {
            cmds = loop(stage, cmds);
            const bool isRight = stage.squad.bot(kBot).goal().kind == GoalKind::Hold &&
                                 isStill(senses::cmdOf(cmds, kBot)) &&
                                 stage.squad.team.claim(kBot) == -1;
            wrongCalls += isRight ? 0 : 1;
        }
        REQUIRE(stage.squad.team.inFight(kMate));
        CHECK(wrongCalls == 0);
        // The bot has decided: the target is where the test put it, not its spawn point.
        checkGoal(stage.squad.bot(kBot).goal(), {GoalKind::Hold, kBotSpot, -1});
    }

    SUBCASE("an empty graph gives lanes and no post") {
        const std::span<const float> noTimes;
        Stage stage({.spawns = kTeamSize, .hasZone = true, .hasLanes = true},
                    zoneConfig(kTeamSize, kNeverTicks), kNoHuman, kSeed, false);
        BotTeam &team = stage.squad.team;
        // Two bots to place: every row gives a lane to both.
        CHECK(team.lane(kBot) >= 0);
        CHECK(team.lane(kMate) >= 0);
        CHECK_FALSE(team.post(kBot).has_value());
        CHECK_FALSE(team.post(kMate).has_value());
        CHECK(team.claimNear(kBot, kZoneCentre, stage.graph, noTimes) == -1);
        CHECK(team.claim(kBot) == -1);
    }
}

// Criterion R11, the team. The contrast is slot 0 of the team: it has a lane, a post and a claim.
TEST_CASE(
    "refusal: a team gives no lane and no claim and no post to a slot that it does not place") {
    constexpr int kFive = kMaxTeamSize;
    const std::span<const float> noTimes;
    Ground ground({.spawns = kFive, .hasZone = true, .hasLanes = true},
                  zoneConfig(kFive, kNeverTicks));
    BotTeam team;
    BotTeam teamOfOtherHuman;
    const BotTeam teamWithNoReset;
    team.reset(rounds::kTeamA, kDifficulty, kSeed, kNoHuman);
    teamOfOtherHuman.reset(rounds::kTeamA, kDifficulty, kSeed, kEnemy);
    REQUIRE(nextRoundStart(ground.world, [&] {
        team.update(ground.world, ground.graph);
        teamOfOtherHuman.update(ground.world, ground.graph);
    }));

    // The contrast.
    CHECK(team.lane(kBot) >= 0);
    CHECK(team.post(kBot).has_value());
    CHECK(team.claimNear(kBot, kZoneCentre, ground.graph, noTimes) ==
          nearestNavNode(ground.graph, kZoneCentre));
    CHECK(team.claim(kBot) != -1);

    for (const int slot : {-1, kMaxPlayers, kEnemy}) {
        CAPTURE(slot);
        CHECK(team.lane(slot) == -1);
        CHECK(team.claim(slot) == -1);
        CHECK_FALSE(team.post(slot).has_value());
        CHECK(team.claimNear(slot, laneTarget(0), ground.graph, noTimes) == -1);
        CHECK(team.claim(slot) == -1);
        team.release(slot);
        CHECK(team.claim(slot) == -1);
    }
    for (int slot = -1; slot <= kMaxPlayers; ++slot) {
        CAPTURE(slot);
        CHECK(teamWithNoReset.lane(slot) == -1);
        CHECK(teamWithNoReset.claim(slot) == -1);
        CHECK_FALSE(teamWithNoReset.post(slot).has_value());
    }

    CHECK(roundPlanRows(0).empty());
    CHECK(roundPlanRows(kFive + 1).empty());
    CHECK(roundPlanRows(-1).empty());

    // A human of the other team is no human of this team: no escort, and five bots to place.
    CHECK(teamOfOtherHuman.escortSlot() == -1);
    CHECK(rowIndex(roundPlanRows(kFive), laneCounts(teamOfOtherHuman, rounds::kTeamA)) >= 0);
    CHECK(placesOnly(teamOfOtherHuman, rounds::kTeamA, kFive));
}
