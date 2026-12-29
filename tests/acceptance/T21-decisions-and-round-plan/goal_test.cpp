#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/bot_team.h"
#include "bots/nav_graph.h"
#include "bots/perception.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include "decide.h"

#include <glm/glm.hpp>

#include <optional>
#include <string>
#include <vector>

using namespace p341;
using namespace decide;

namespace {

// Slot 0 is the bot of every row. Slot 1 is its teammate, slot 5 the enemy. Slot 6 is dead in every
// row, so it gives no belief and holds no zone.
constexpr int kBot = 0;
constexpr int kMate = 1;
constexpr int kEnemy = 5;
constexpr int kSpareEnemy = 6;
constexpr int kTeamSize = 2;

// The bot stands west of the zone and looks east, at the zone. The teammate and the enemy start
// behind it, 128 units from each other, so the teammate has a clear shot at the enemy.
constexpr glm::vec3 kBotSpot{-512.0f, 0.0f, kFloorOriginZ};
constexpr glm::vec3 kMateSpot{-640.0f, 64.0f, kFloorOriginZ};
constexpr glm::vec3 kHiddenSpot{-640.0f, -64.0f, kFloorOriginZ};
constexpr glm::vec3 kViewSpot{-320.0f, 0.0f, kFloorOriginZ}; // in front of the bot, not in the zone
constexpr glm::vec3 kZoneSpot{-64.0f, 0.0f, kFloorOriginZ};  // in front of the bot, in the zone

constexpr int kSeenLoops = 5;                // the loops in which the bot sees the enemy of Chase
constexpr int kHalfHealth = kFullHealth / 2; // "health 50" of plan.md
constexpr int kZoneOff = -1;                 // `unlockTicks` of a row with the zone off

// With a zone and no post: LanePost scores in no row but the one of kLaneField.
const Field kZoneField{.spawns = kTeamSize, .hasZone = true, .hasClosedSpawn = true};
const Field kLaneField{.spawns = kTeamSize, .hasZone = true, .hasLanes = true};
const Field kBareField{.spawns = kTeamSize};

Bot &botOf(Stage &stage) { return stage.squad.bot(kBot); }

// The scene of every row: the bot looks east from kBotSpot. Its teammate and the enemy stand behind
// it and make no sound. So the bot perceives nobody, and nobody is in a fight.
void arrange(Stage &stage) {
    senses::placeLooking(stage.world, kBot, kBotSpot, kEast);
    senses::placeLooking(stage.world, kMate, kMateSpot, kEast);
    senses::placeLooking(stage.world, kEnemy, kHiddenSpot, kEast);
    players::kill(stage.world, kSpareEnemy);
}

void requireNoContact(Stage &stage) {
    REQUIRE(botOf(stage).beliefs().empty());
    REQUIRE_FALSE(stage.squad.team.inFight(kBot));
    REQUIRE_FALSE(stage.squad.team.inFight(kMate));
}

// The bot sees the enemy at kViewSpot for kSeenLoops loops. Then the enemy stands behind the bot
// again, with no sound. The bot keeps a belief at kViewSpot, where the enemy is not.
void rememberEnemy(Stage &stage) {
    arrange(stage);
    senses::placeLooking(stage.world, kEnemy, kViewSpot, kWest);
    loopStill(stage, kSeenLoops);
    REQUIRE(senses::seesNow(stage.world, botOf(stage), kEnemy));
    senses::placeLooking(stage.world, kEnemy, kHiddenSpot, kEast);
}

// The belief of `rememberEnemy` in the last call: the only one, not visible now, at kViewSpot.
Belief remembered(Stage &stage) {
    const std::optional<Belief> belief = senses::beliefAbout(botOf(stage), kEnemy);
    const std::string beliefs = senses::text(botOf(stage));
    CAPTURE(beliefs);
    REQUIRE(belief.has_value());
    REQUIRE(botOf(stage).beliefs().size() == 1U);
    REQUIRE(belief->age > 0);
    REQUIRE(belief->position == kViewSpot);
    REQUIRE(playerOf(stage.world, kEnemy).origin != belief->position);
    return *belief;
}

// The teammate is alive, in a fight and inside kHelpSeconds of the bot.
void requireFightNearby(Stage &stage) {
    REQUIRE(playerOf(stage.world, kMate).alive);
    REQUIRE(stage.squad.team.inFight(kMate));
    REQUIRE_FALSE(stage.squad.team.inFight(kBot));
    REQUIRE(travelSeconds(stage.graph, playerOf(stage.world, kBot).origin,
                          playerOf(stage.world, kMate).origin) <= kHelpSeconds);
}

void requireZone(Stage &stage, bool isUnlocked, int holder) {
    REQUIRE(stage.world.state().zoneUnlocked == isUnlocked);
    REQUIRE(int{stage.world.state().zoneHolder} == holder);
}

// --- The rows of A1 ------------------------------------------------------------------------------
// Each row arranges its scene, loops to the first decision call of the bot and gives the goal that
// the bot must have then. In each row another goal scores too, with a lower score.

// Fight 1.0 against the unlocked zone 0.5.
BotGoal fightVisible(Stage &stage) {
    arrange(stage);
    senses::placeLooking(stage.world, kEnemy, kViewSpot, kWest);
    loopToFirstDecision(stage, kBot);
    REQUIRE(senses::seesNow(stage.world, botOf(stage), kEnemy));
    requireZone(stage, true, kNone);
    return {GoalKind::Fight, playerOf(stage.world, kEnemy).origin, kEnemy};
}

// Fight 1.0 against the zone 0.9: the enemy stands in the zone alone, so its counter runs.
BotGoal fightWithFullHealth(Stage &stage) {
    arrange(stage);
    senses::placeLooking(stage.world, kEnemy, kZoneSpot, kWest);
    loopToFirstDecision(stage, kBot);
    REQUIRE(senses::seesNow(stage.world, botOf(stage), kEnemy));
    REQUIRE(playerOf(stage.world, kBot).health == kFullHealth);
    requireZone(stage, true, rounds::kTeamB);
    return {GoalKind::Fight, playerOf(stage.world, kEnemy).origin, kEnemy};
}

// The same scene with half the health: Fight 0.8 against the zone 0.9.
BotGoal zoneWithHalfHealth(Stage &stage) {
    arrange(stage);
    senses::placeLooking(stage.world, kEnemy, kZoneSpot, kWest);
    shots::editPlayer(stage.world, kBot, [](PlayerState &player) { player.health = kHalfHealth; });
    loopToFirstDecision(stage, kBot);
    REQUIRE(senses::seesNow(stage.world, botOf(stage), kEnemy));
    REQUIRE(playerOf(stage.world, kBot).health == kHalfHealth);
    requireZone(stage, true, rounds::kTeamB);
    return {GoalKind::Zone, kZoneCentre, -1};
}

// The locked zone 0.15 against Hold 0.1 with the factor of the current goal.
BotGoal zoneLocked(Stage &stage) {
    arrange(stage);
    loopToFirstDecision(stage, kBot);
    requireNoContact(stage);
    requireZone(stage, false, kNone);
    return {GoalKind::Zone, kZoneCentre, -1};
}

// Chase 0.45 against the locked zone 0.15.
BotGoal chaseRemembered(Stage &stage) {
    rememberEnemy(stage);
    loopToFirstDecision(stage, kBot);
    const Belief belief = remembered(stage);
    requireZone(stage, false, kNone);
    return {GoalKind::Chase, belief.position, kEnemy};
}

// The unlocked zone 0.5 against Chase 0.45.
BotGoal zoneUnlocked(Stage &stage) {
    rememberEnemy(stage);
    loopToFirstDecision(stage, kBot);
    static_cast<void>(remembered(stage));
    requireZone(stage, true, kNone);
    return {GoalKind::Zone, kZoneCentre, -1};
}

// The zone 0.9 against Help 0.55. The bot looks west, away from the zone. The enemy stands in the
// zone, and the teammate hits it from kViewSpot, outside the zone. A shot of a teammate gives no
// belief, so the bot perceives nobody.
BotGoal zoneContested(Stage &stage) {
    arrange(stage);
    senses::placeLooking(stage.world, kBot, kBotSpot, kWest);
    senses::placeLooking(stage.world, kMate, kViewSpot, kEast);
    senses::placeLooking(stage.world, kEnemy, kZoneSpot, kWest);
    hit(stage, kMate, kEnemy);
    loopToFirstDecision(stage, kBot);
    REQUIRE(botOf(stage).beliefs().empty());
    requireFightNearby(stage);
    requireZone(stage, true, rounds::kTeamB);
    return {GoalKind::Zone, kZoneCentre, -1};
}

// Help 0.55 against the unlocked zone 0.5. The teammate hits the enemy behind the bot.
BotGoal helpTeammate(Stage &stage) {
    arrange(stage);
    hit(stage, kMate, kEnemy);
    loopToFirstDecision(stage, kBot);
    REQUIRE(botOf(stage).beliefs().empty());
    requireFightNearby(stage);
    requireZone(stage, true, kNone);
    return {GoalKind::Help, playerOf(stage.world, kMate).origin, kMate};
}

// The lane post 0.5 against the locked zone 0.15, on a field with lane entities.
BotGoal lanePost(Stage &stage) {
    arrange(stage);
    loopToFirstDecision(stage, kBot);
    requireNoContact(stage);
    requireZone(stage, false, kNone);
    REQUIRE(stage.squad.team.lane(kBot) >= 0);
    const std::optional<glm::vec3> post = stage.squad.team.post(kBot);
    REQUIRE(post.has_value());
    return {GoalKind::LanePost, *post, -1};
}

// Hold on a field with no zone and no lane. The living enemy stands behind the bot. The target is
// the place where the test put the bot after the round start: so the bot has decided, and it is
// not the `Hold` of a round start or of a dead player.
BotGoal holdWithNoTarget(Stage &stage) {
    arrange(stage);
    loopToFirstDecision(stage, kBot);
    requireNoContact(stage);
    REQUIRE(playerOf(stage.world, kBot).alive);
    REQUIRE(playerOf(stage.world, kEnemy).alive);
    REQUIRE(senses::viewAngle(stage.world, kBot, kEnemy) > kViewHalfAngle);
    REQUIRE(kBotSpot != spawnSpot(0, 0));
    return {GoalKind::Hold, kBotSpot, -1};
}

struct GoalRow {
    const char *name;
    Field field;
    int unlockTicks; // of the zone. kZoneOff: the zone is off
    BotGoal (*play)(Stage &);
};

std::vector<GoalRow> goalRows() {
    return {
        {"Fight: a visible enemy", kZoneField, kUnlockSoon, fightVisible},
        {"Fight: the enemy counter runs and the bot has full health", kZoneField, kUnlockSoon,
         fightWithFullHealth},
        {"Zone: the enemy counter runs and the bot has half its health", kZoneField, kUnlockSoon,
         zoneWithHalfHealth},
        {"Zone: locked wins against Hold", kZoneField, kNeverTicks, zoneLocked},
        {"Chase: an enemy seen and then hidden wins against the locked zone", kZoneField,
         kNeverTicks, chaseRemembered},
        {"Zone: unlocked wins against Chase", kZoneField, kUnlockSoon, zoneUnlocked},
        {"Zone: contested wins against Help", kZoneField, kUnlockSoon, zoneContested},
        {"Help: a teammate in a fight wins against the unlocked zone", kZoneField, kUnlockSoon,
         helpTeammate},
        {"LanePost: no contact after the round start", kLaneField, kNeverTicks, lanePost},
        {"Hold: no zone and no lane and an enemy behind the bot", kBareField, kZoneOff,
         holdWithNoTarget},
    };
}

MatchConfig configOf(const GoalRow &row) {
    return row.unlockTicks == kZoneOff ? plainConfig(kTeamSize)
                                       : zoneConfig(kTeamSize, row.unlockTicks);
}

} // namespace

// Criterion A1 (PLAN 9, decision 134). The rows rely on the order of the [tune] scores, so the
// test asserts that order first, from the constants.
TEST_CASE("goal: each goal row wins by its score and gives its target and slot") {
    const float fullHealthFight = kFightScoreBase + kFightScoreHealth;
    const float halfHealthFight = kFightScoreBase + (kFightScoreHealth * 0.5f);
    REQUIRE(kHoldScore * kKeepGoalFactor < kZoneScoreLocked);
    REQUIRE(kZoneScoreLocked < kChaseScore);
    REQUIRE(kZoneScoreLocked < kLanePostScore);
    REQUIRE(kChaseScore < kZoneScoreUnlocked);
    REQUIRE(kZoneScoreUnlocked < kHelpScore);
    REQUIRE(kHelpScore < kZoneScoreContested);
    REQUIRE(halfHealthFight < kZoneScoreContested);
    REQUIRE(kZoneScoreContested < fullHealthFight);

    for (const GoalRow &row : goalRows()) {
        CAPTURE(row.name);
        Stage stage(row.field, configOf(row));
        const BotGoal wanted = row.play(stage);
        checkGoal(botOf(stage).goal(), wanted);
    }
}

// Criterion A2 (PLAN 9, decision 23, owner answer 5). The bot of the first subcase holds Chase when
// the zone unlocks. The bot of the second subcase has the same belief and the same unlocked zone at
// its decision, but its goal is the Hold of the round start.
TEST_CASE("goal: the factor of the current goal keeps Chase against the unlocked zone") {
    REQUIRE(kZoneScoreUnlocked > kChaseScore);
    REQUIRE(kZoneScoreUnlocked <= kKeepGoalFactor * kChaseScore);
    REQUIRE(kHelpScore > kKeepGoalFactor * kChaseScore);

    SUBCASE("a bot with goal Chase keeps it and then takes Help") {
        // The zone unlocks between the first and the second decision of the bot.
        const int unlockTicks = kDecisionTicks + (kDecisionTicks / 2);
        Stage stage(kZoneField, zoneConfig(kTeamSize, unlockTicks));
        rememberEnemy(stage);
        loopToFirstDecision(stage, kBot);
        requireZone(stage, false, kNone);
        checkGoal(botOf(stage).goal(), {GoalKind::Chase, remembered(stage).position, kEnemy});

        // The second decision: the unlocked zone scores more than Chase, but not more than
        // kKeepGoalFactor times as much.
        loopToDecision(stage, kBot);
        requireZone(stage, true, kNone);
        REQUIRE_FALSE(stage.squad.team.inFight(kMate));
        checkGoal(botOf(stage).goal(), {GoalKind::Chase, remembered(stage).position, kEnemy});

        // The teammate hits the enemy behind the bot. The third decision: Help scores more than
        // kKeepGoalFactor times Chase. The belief is still there.
        hit(stage, kMate, kEnemy);
        loopToDecision(stage, kBot);
        static_cast<void>(remembered(stage));
        requireFightNearby(stage);
        checkGoal(botOf(stage).goal(),
                  {GoalKind::Help, playerOf(stage.world, kMate).origin, kMate});
    }

    SUBCASE("the contrast: a bot with goal Hold in the same state takes Zone") {
        Stage stage(kZoneField, zoneConfig(kTeamSize, kUnlockSoon));
        rememberEnemy(stage);
        loopToFirstDecision(stage, kBot);
        static_cast<void>(remembered(stage));
        requireZone(stage, true, kNone);
        REQUIRE_FALSE(stage.squad.team.inFight(kMate));
        checkGoal(botOf(stage).goal(), {GoalKind::Zone, kZoneCentre, -1});
    }
}
