#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/bot_team.h"
#include "bots/nav_graph.h"
#include "bots/perception.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include "decide.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

using namespace p341;
using namespace decide;

namespace {

constexpr int kBot = 0;
constexpr int kMate = 1;
constexpr int kEnemy = 5;
constexpr int kSpareEnemy = 6; // dead in every scene
constexpr int kTeamSize = 2;

Bot &botOf(Stage &stage) { return stage.squad.bot(kBot); }

// --- R1 ------------------------------------------------------------------------------------------

// The two bots stand side by side and look east. The enemy starts behind both of them.
constexpr glm::vec3 kPairBotSpot{-512.0f, 0.0f, kFloorOriginZ};
constexpr glm::vec3 kPairMateSpot{-512.0f, 64.0f, kFloorOriginZ};
constexpr glm::vec3 kPairHiddenSpot{-640.0f, 32.0f, kFloorOriginZ};
constexpr glm::vec3 kPairViewSpot{-320.0f, 32.0f, kFloorOriginZ};

// --- R2 ------------------------------------------------------------------------------------------

// The bot and its teammate look west. The enemy starts far behind them, in the east: a shot from
// there is outside kWeaponFireRadius of both, so a hit gives a fight and no belief.
constexpr glm::vec3 kWestBotSpot{-512.0f, 0.0f, kFloorOriginZ};
constexpr glm::vec3 kWestMateSpot{-512.0f, 64.0f, kFloorOriginZ};
constexpr glm::vec3 kFarSpot{320.0f, 0.0f, kFloorOriginZ};
constexpr glm::vec3 kWestViewSpot{-672.0f, 0.0f, kFloorOriginZ}; // in front of the bot

// The round of R2 is long enough for a belief to end by its age and for four decisions more.
constexpr int kContactRoundTicks = kMemoryTicks + (8 * kDecisionTicks);

void perceiveEnemy(Stage &stage) {
    senses::placeLooking(stage.world, kEnemy, kWestViewSpot, kEast);
    loopStill(stage);
    REQUIRE(senses::seesNow(stage.world, botOf(stage), kEnemy));
    REQUIRE_FALSE(stage.squad.team.inFight(kBot));
    REQUIRE_FALSE(stage.squad.team.inFight(kMate));
}

void damageBot(Stage &stage) {
    hit(stage, kEnemy, kBot);
    REQUIRE(botOf(stage).beliefs().empty());
    REQUIRE(stage.squad.team.inFight(kBot));
    REQUIRE_FALSE(stage.squad.team.inFight(kMate));
}

void damageTeammate(Stage &stage) {
    hit(stage, kEnemy, kMate);
    REQUIRE(botOf(stage).beliefs().empty());
    REQUIRE(stage.squad.team.inFight(kMate));
    REQUIRE_FALSE(stage.squad.team.inFight(kBot));
}

struct ContactRow {
    const char *name;
    void (*contact)(Stage &);
};

// --- R7 ------------------------------------------------------------------------------------------

// The bot stands east of the west screen and looks west, at the screen. The teammate hits the enemy
// behind a screen: the west one for "near", the east one for "far".
constexpr glm::vec3 kScreenBotSpot{-640.0f, 0.0f, kFloorOriginZ};

struct HelpRow {
    const char *name;
    glm::vec3 mateSpot;
    glm::vec3 enemySpot;
    bool isNear;   // the travel time is at most kHelpSeconds
    bool isKilled; // the teammate dies after its hit
    bool wantsHelp;
};

std::vector<HelpRow> helpRows() {
    const glm::vec3 nearMate{-864.0f, 32.0f, kFloorOriginZ};
    const glm::vec3 nearEnemy{-864.0f, -96.0f, kFloorOriginZ};
    const glm::vec3 farMate{864.0f, 32.0f, kFloorOriginZ};
    const glm::vec3 farEnemy{864.0f, -96.0f, kFloorOriginZ};
    return {
        {"a teammate in a fight behind a wall and inside kHelpSeconds", nearMate, nearEnemy, true,
         false, true},
        {"a teammate in a fight with a travel time above kHelpSeconds", farMate, farEnemy, false,
         false, false},
        {"a dead teammate that is still in a fight", nearMate, nearEnemy, true, true, false},
    };
}

} // namespace

// Criterion R1 (PLAN 9, ADR 9 rule 4, owner answer 4). The zone is locked and no lane has a post,
// so both bots take Zone at their first decision. Then the enemy comes into the view of
// both, between two decisions, and both take Fight at their second decision. Each loop compares
// the goal of each bot with its goal of the loop before.
TEST_CASE("decision: a goal changes only in the decision call of its slot") {
    Stage stage({.spawns = kTeamSize, .hasZone = true, .hasClosedSpawn = true},
                zoneConfig(kTeamSize, kNeverTicks));
    senses::placeLooking(stage.world, kBot, kPairBotSpot, kEast);
    senses::placeLooking(stage.world, kMate, kPairMateSpot, kEast);
    senses::placeLooking(stage.world, kEnemy, kPairHiddenSpot, kEast);
    players::kill(stage.world, kSpareEnemy);

    // The loop after which the enemy stands in view: after the first decision of both bots and
    // before the second decision of both.
    const std::uint64_t showTick =
        static_cast<std::uint64_t>(kDecisionTicks + (kDecisionTicks / 2));
    const std::array<int, 2> slots{kBot, kMate};
    std::array<BotGoal, 2> last{stage.squad.bot(kBot).goal(), stage.squad.bot(kMate).goal()};
    std::array<std::vector<std::uint64_t>, 2> changeTicks;
    std::array<std::vector<GoalKind>, 2> changeKinds;
    int changesElsewhere = 0;
    for (int call = 0; call < 3 * kDecisionTicks; ++call) {
        loopStill(stage);
        const std::uint64_t tick = stage.world.state().tick;
        for (std::size_t index = 0; index < slots.size(); ++index) {
            const BotGoal goal = stage.squad.bot(slots[index]).goal();
            if (!isSame(goal, last[index])) {
                changeTicks[index].push_back(tick);
                changeKinds[index].push_back(goal.kind);
                changesElsewhere += isDecisionCall(stage.world, slots[index]) ? 0 : 1;
            }
            last[index] = goal;
        }
        if (tick == showTick) {
            senses::placeLooking(stage.world, kEnemy, kPairViewSpot, kWest);
        }
    }
    REQUIRE(senses::seesNow(stage.world, stage.squad.bot(kBot), kEnemy));
    REQUIRE(senses::seesNow(stage.world, stage.squad.bot(kMate), kEnemy));

    CHECK(changesElsewhere == 0);
    for (std::size_t index = 0; index < slots.size(); ++index) {
        const int slot = slots[index];
        CAPTURE(slot);
        const std::uint64_t first = firstDecisionTick(slot);
        const std::uint64_t second = first + static_cast<std::uint64_t>(kDecisionTicks);
        REQUIRE(first < showTick);
        REQUIRE(showTick < second);
        REQUIRE(changeTicks[index].size() == 2U);
        CHECK(changeTicks[index][0] == first);
        CHECK(changeKinds[index][0] == GoalKind::Zone);
        CHECK(changeTicks[index][1] == second);
        CHECK(changeKinds[index][1] == GoalKind::Fight);
    }
    // The two bots change in different calls.
    REQUIRE(changeTicks[0].size() == 2U);
    REQUIRE(changeTicks[1].size() == 2U);
    CHECK(changeTicks[0][0] != changeTicks[1][0]);
    CHECK(changeTicks[0][1] != changeTicks[1][1]);
}

// Criterion R2 (PLAN 9, owner answer 6). The bot holds LanePost at its first decision. Then comes
// the contact of the row. From the next decision on the goal is not LanePost: not while the
// contact lasts, and not after the belief and the fight have ended. The round limit starts a new
// round, and there the bot takes LanePost again.
TEST_CASE("contact: the first contact ends the lane post until the next round start") {
    const std::vector<ContactRow> rows{
        {"the bot perceives an enemy", perceiveEnemy},
        {"the bot takes damage", damageBot},
        {"a teammate takes damage", damageTeammate},
    };
    REQUIRE(glm::distance(kWestBotSpot, kFarSpot) > kWeaponFireRadius);
    REQUIRE(glm::distance(kWestMateSpot, kFarSpot) > kWeaponFireRadius);

    for (const ContactRow &row : rows) {
        CAPTURE(row.name);
        MatchConfig config = zoneConfig(kTeamSize, kNeverTicks);
        config.roundLimitTicks = kContactRoundTicks;
        config.roundEndTicks = rounds::kRoundEnd;
        Stage stage({.spawns = kTeamSize, .hasZone = true, .hasLanes = true}, config);
        senses::placeLooking(stage.world, kBot, kWestBotSpot, kWest);
        senses::placeLooking(stage.world, kMate, kWestMateSpot, kWest);
        senses::placeLooking(stage.world, kEnemy, kFarSpot, kWest);
        players::kill(stage.world, kSpareEnemy);

        loopToFirstDecision(stage, kBot);
        REQUIRE(botOf(stage).beliefs().empty());
        REQUIRE(stage.squad.team.post(kBot).has_value());
        REQUIRE(botOf(stage).goal().kind == GoalKind::LanePost);

        row.contact(stage);
        loopToDecision(stage, kBot);
        CHECK(botOf(stage).goal().kind != GoalKind::LanePost);

        // The enemy goes back behind the bot. The belief ends by its age and the fight by its time.
        senses::placeLooking(stage.world, kEnemy, kFarSpot, kWest);
        int lanePostCalls = 0;
        bool isOver = false;
        for (int call = 0; call < kMemoryTicks + kFightTicks && !isOver; ++call) {
            loopStill(stage);
            lanePostCalls += botOf(stage).goal().kind == GoalKind::LanePost ? 1 : 0;
            isOver = botOf(stage).beliefs().empty() && !stage.squad.team.inFight(kBot) &&
                     !stage.squad.team.inFight(kMate);
        }
        REQUIRE(isOver);
        // Two decisions with no belief and no fight.
        for (int call = 0; call < 2 * kDecisionTicks; ++call) {
            loopStill(stage);
            lanePostCalls += botOf(stage).goal().kind == GoalKind::LanePost ? 1 : 0;
        }
        REQUIRE(stage.world.state().phase == MatchPhase::Playing);
        REQUIRE(stage.world.state().roundsWon == rounds::Score{0, 0});
        REQUIRE(botOf(stage).beliefs().empty());
        REQUIRE(stage.squad.team.post(kBot).has_value());
        CHECK(lanePostCalls == 0);

        // The next round: every player stands behind its screen, so there is no contact.
        REQUIRE(loopToRoundStart(stage, kContactRoundTicks));
        loopToDecision(stage, kBot);
        REQUIRE(botOf(stage).beliefs().empty());
        REQUIRE_FALSE(stage.squad.team.inFight(kBot));
        REQUIRE_FALSE(stage.squad.team.inFight(kMate));
        const std::optional<glm::vec3> post = stage.squad.team.post(kBot);
        REQUIRE(post.has_value());
        checkGoal(botOf(stage).goal(), {GoalKind::LanePost, *post, -1});
    }
}

// Criterion R7 (decisions 365 and 372). The field has no zone and no lane, so a bot with no Help
// goal holds. The bot never sees or hears the enemy: the hit is behind a screen, and the shot is
// the one of its teammate.
TEST_CASE("help: a bot helps a living teammate in a fight inside kHelpSeconds through a wall") {
    for (const HelpRow &row : helpRows()) {
        CAPTURE(row.name);
        Stage stage({.spawns = kTeamSize}, plainConfig(kTeamSize));
        senses::placeLooking(stage.world, kBot, kScreenBotSpot, kWest);
        senses::placeLooking(stage.world, kMate, row.mateSpot, kEast);
        senses::placeLooking(stage.world, kEnemy, row.enemySpot, kEast);
        players::kill(stage.world, kSpareEnemy);

        hit(stage, kMate, kEnemy);
        if (row.isKilled) {
            players::kill(stage.world, kMate);
        }
        loopToFirstDecision(stage, kBot);

        // The fixture: the teammate is in a fight, behind a wall, and the bot knows no enemy.
        REQUIRE(stage.squad.team.inFight(kMate));
        REQUIRE(playerOf(stage.world, kMate).alive == !row.isKilled);
        REQUIRE_FALSE(senses::hasClearRay(stage.world, kBot, kMate));
        REQUIRE_FALSE(senses::hasClearRay(stage.world, kBot, kEnemy));
        REQUIRE(botOf(stage).beliefs().empty());
        const float seconds =
            travelSeconds(stage.graph, kScreenBotSpot, playerOf(stage.world, kMate).origin);
        CAPTURE(seconds);
        REQUIRE((seconds <= kHelpSeconds) == row.isNear);
        REQUIRE(seconds != kNavUnreachable);

        const BotGoal wanted =
            row.wantsHelp ? BotGoal{GoalKind::Help, playerOf(stage.world, kMate).origin, kMate}
                          : BotGoal{GoalKind::Hold, kScreenBotSpot, -1};
        checkGoal(botOf(stage).goal(), wanted);
    }
}

// Criterion R8 (owner answer 8, decision 112). Five bots stand on their spawn points behind the
// screen: no contact. Every row for five bots puts a bot on each lane.
TEST_CASE("target: a lane with no target has no post and a field with no zone gives no Zone goal") {
    constexpr int kFive = kMaxTeamSize;

    SUBCASE("a zone and no lane entity") {
        Stage stage({.spawns = kFive, .hasZone = true}, zoneConfig(kFive, kNeverTicks));
        loopStill(stage, 2 * kDecisionTicks);
        int outerBots = 0;
        int middleBots = 0;
        for (int slot = 0; slot < kFive; ++slot) {
            CAPTURE(slot);
            const int lane = stage.squad.team.lane(slot);
            REQUIRE(lane >= 0);
            REQUIRE(lane < kLaneCount);
            const GoalKind kind = stage.squad.bot(slot).goal().kind;
            if (lane == 1) {
                // The contrast: the lane of the zone has a post.
                ++middleBots;
                CHECK(stage.squad.team.post(slot).has_value());
                CHECK(kind == GoalKind::LanePost);
            } else {
                // The locked zone is the best goal that is left.
                ++outerBots;
                CHECK_FALSE(stage.squad.team.post(slot).has_value());
                CHECK(kind == GoalKind::Zone);
            }
        }
        REQUIRE(outerBots > 0);
        REQUIRE(middleBots > 0);
    }

    SUBCASE("lane entities and no zone") {
        Stage stage({.spawns = kFive, .hasLanes = true}, plainConfig(kFive));
        int zoneCalls = 0;
        for (int call = 0; call < 2 * kDecisionTicks; ++call) {
            loopStill(stage);
            for (int slot = 0; slot < kFive; ++slot) {
                zoneCalls += stage.squad.bot(slot).goal().kind == GoalKind::Zone ? 1 : 0;
            }
        }
        CHECK(zoneCalls == 0);
        int outerBots = 0;
        int middleBots = 0;
        for (int slot = 0; slot < kFive; ++slot) {
            CAPTURE(slot);
            const int lane = stage.squad.team.lane(slot);
            REQUIRE(lane >= 0);
            REQUIRE(lane < kLaneCount);
            const BotGoal goal = stage.squad.bot(slot).goal();
            if (lane == 1) {
                // No zone: no post and no Zone goal. Only Hold is left.
                ++middleBots;
                CHECK_FALSE(stage.squad.team.post(slot).has_value());
                checkGoal(goal, {GoalKind::Hold, playerOf(stage.world, slot).origin, -1});
            } else {
                // The contrast: an outer lane has a post.
                ++outerBots;
                CHECK(stage.squad.team.post(slot).has_value());
                CHECK(goal.kind == GoalKind::LanePost);
            }
        }
        REQUIRE(outerBots > 0);
        REQUIRE(middleBots > 0);
    }
}
