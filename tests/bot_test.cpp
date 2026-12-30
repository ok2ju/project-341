#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/bot_team.h"
#include "bots/nav_graph.h"
#include "sim/match_config.h"
#include "sim/world.h"

#include "acceptance/T21-decisions-and-round-plan/decide.h"
#include "acceptance/T32-characters-3-to-6/roster.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

using namespace p341;
using namespace decide;

// The rules of `Bot` that no acceptance test of T21 and T32 covers.

namespace {

constexpr int kBot = 0;
constexpr int kMate = 1;
constexpr int kMate2 = 2;
constexpr int kEnemy = 5;
constexpr int kEnemy2 = 6;
constexpr float kNorth = 90.0f;

// The bot looks east from here. The other spots stand west of it, out of its view.
constexpr glm::vec3 kBotSpot{-512.0f, 0.0f, kFloorOriginZ};
constexpr glm::vec3 kBehindNorth{-640.0f, 64.0f, kFloorOriginZ};
constexpr glm::vec3 kBehindSouth{-640.0f, -64.0f, kFloorOriginZ};
constexpr glm::vec3 kMateSpot{-640.0f, 160.0f, kFloorOriginZ};
// Two spots in its view that are equally near, and one that is farther away.
constexpr glm::vec3 kViewNorth{-320.0f, 64.0f, kFloorOriginZ};
constexpr glm::vec3 kViewSouth{-320.0f, -64.0f, kFloorOriginZ};
constexpr glm::vec3 kViewFar{-192.0f, 0.0f, kFloorOriginZ};

// A room with a block that is too high for a jump. A player that stands on it can drop, but no path
// leads up.
constexpr float kBlockTop = 96.0f;
constexpr glm::vec3 kOnBlock{320.0f, 0.0f, kBlockTop + kFloorOriginZ};

struct BlockRoom {
    MapData map;
    NavGraph graph;
    World world;
    Squad squad;

    explicit BlockRoom(int humanSlot)
        : map(nav::roomMap({-640.0f, -256.0f, 0.0f}, {640.0f, 256.0f, 320.0f},
                           movement::box({256.0f, -64.0f, 0.0f}, {384.0f, 64.0f, kBlockTop}),
                           movement::spawn({-320.0f, -64.0f, kFloorOriginZ}, kEast, 0) +
                               movement::spawn({-320.0f, 64.0f, kFloorOriginZ}, kEast, 0) +
                               movement::spawn({-576.0f, -128.0f, kFloorOriginZ}, kEast, 1) +
                               movement::spawn({-576.0f, 128.0f, kFloorOriginZ}, kEast, 1))),
          graph(buildNavGraph(map)), squad(rounds::kTeamA, 2, kSeed, humanSlot) {
        players::loadWorld(world, map, plainConfig(2), kSeed);
    }

    // The world holds a pointer to `map`.
    BlockRoom(const BlockRoom &) = delete;
    BlockRoom &operator=(const BlockRoom &) = delete;

    players::Commands loop(const players::Commands &cmds) {
        world.tick(cmds);
        squad.team.update(world, graph);
        players::Commands next = senses::holdStill(world);
        for (const int slot : squad.botSlots()) {
            senses::cmdOf(next, slot) = squad.bot(slot).think(world, graph, squad.team);
        }
        return next;
    }

    void loopStillToDecision(int slot) {
        do {
            static_cast<void>(loop(senses::holdStill(world)));
        } while (!isDecisionCall(world, slot));
    }

    std::vector<float> timesFrom(int slot) const {
        return navTravelTimes(graph, nearestNavNode(graph, playerOf(world, slot).origin));
    }
};

} // namespace

// Decision 392. The round limit ends each round while the bot is past the screen in front of its
// spawn point and still on the way to its post. When the next round gives the same lane, the
// destination is the same one too. A follower that kept its path would then push the bot from the
// spawn point into the screen.
TEST_CASE("bot: a round start gives a new path to an equal destination") {
    constexpr int kRounds = 12;
    MatchConfig config = plainConfig(1);
    config.roundLimitTicks = 220;
    config.roundEndTicks = rounds::kRoundEnd;
    Stage stage({.hasZone = true, .hasLanes = true}, config);

    players::Commands cmds = senses::holdStill(stage.world);
    int equalLanes = 0; // rounds with the lane of the round before
    for (int round = 0; round < kRounds; ++round) {
        const int lane = stage.squad.team.lane(kBot);
        glm::vec3 last{0.0f};
        do {
            last = playerOf(stage.world, kBot).origin;
            cmds = loop(stage, cmds);
        } while (!senses::hasRoundStart(stage.world));
        REQUIRE(last.x > -kScreenX);
        equalLanes += stage.squad.team.lane(kBot) == lane ? 1 : 0;
    }
    REQUIRE(equalLanes > 0);
    CHECK(stage.squad.bot(kBot).stuckEvents() == 0);
}

// Decision 392. The test drops the commands of the bot, so its follower counts stuck events.
TEST_CASE("bot: the stuck events of a round stay after the next round start") {
    MatchConfig config = plainConfig(1);
    config.roundLimitTicks = 3 * kStuckWindowTicks;
    config.roundEndTicks = rounds::kRoundEnd;
    Stage stage({.hasZone = true, .hasLanes = true}, config);
    int before = 0;
    do {
        before = stage.squad.bot(kBot).stuckEvents();
        loopStill(stage);
    } while (!senses::hasRoundStart(stage.world));
    REQUIRE(before > 0);
    CHECK(stage.squad.bot(kBot).stuckEvents() == before);
}

// PLAN 9, "the nearest visible enemy", and the lowest slot on a tie.
TEST_CASE("bot: Fight takes the nearest of two visible enemies (table: 3 rows)") {
    struct Row {
        glm::vec3 enemy;
        glm::vec3 enemy2;
        int wanted;
    };
    for (const Row &row : {Row{kViewFar, kViewNorth, kEnemy2}, Row{kViewNorth, kViewFar, kEnemy},
                           Row{kViewNorth, kViewSouth, kEnemy}}) {
        CAPTURE(movement::vec(row.enemy));
        CAPTURE(movement::vec(row.enemy2));
        Stage stage({.spawns = 2}, plainConfig(2));
        senses::placeLooking(stage.world, kBot, kBotSpot, kEast);
        senses::placeLooking(stage.world, kMate, kMateSpot, kEast);
        senses::placeLooking(stage.world, kEnemy, row.enemy, kWest);
        senses::placeLooking(stage.world, kEnemy2, row.enemy2, kWest);
        loopToFirstDecision(stage, kBot);
        REQUIRE(senses::seesNow(stage.world, stage.squad.bot(kBot), kEnemy));
        REQUIRE(senses::seesNow(stage.world, stage.squad.bot(kBot), kEnemy2));
        checkGoal(stage.squad.bot(kBot).goal(),
                  {GoalKind::Fight, playerOf(stage.world, row.wanted).origin, row.wanted});
    }
}

// PLAN 9, "the nearest teammate in a fight", by the travel time, and the lowest slot on a tie. Each
// teammate hits the enemy 64 units west of it, out of view of the bot. In the last row the bot
// looks west at the screen: the teammate behind it is nearer in a straight line and has the longer
// way.
TEST_CASE("bot: Help takes the nearest of two teammates in a fight (table: 4 rows)") {
    constexpr glm::vec3 kNearNorth{-576.0f, 96.0f, kFloorOriginZ};
    constexpr glm::vec3 kNearSouth{-576.0f, -96.0f, kFloorOriginZ};
    constexpr glm::vec3 kFarSouth{-672.0f, -96.0f, kFloorOriginZ};
    constexpr glm::vec3 kToEnemy{-64.0f, 0.0f, 0.0f};
    constexpr glm::vec3 kAtScreen{-kScreenX + 64.0f, 0.0f, kFloorOriginZ};
    constexpr glm::vec3 kBehindScreen{-kScreenX - 64.0f, 0.0f, kFloorOriginZ};
    constexpr glm::vec3 kOpenEast{-448.0f, 0.0f, kFloorOriginZ};
    struct Row {
        glm::vec3 bot;
        float yaw;
        glm::vec3 mate;
        glm::vec3 mate2;
        int wanted;
    };
    REQUIRE(glm::distance(kAtScreen, kBehindScreen) < glm::distance(kAtScreen, kOpenEast));
    for (const Row &row : {Row{kBotSpot, kEast, kFarSouth, kNearNorth, kMate2},
                           Row{kBotSpot, kEast, kNearNorth, kFarSouth, kMate},
                           Row{kBotSpot, kEast, kNearNorth, kNearSouth, kMate},
                           Row{kAtScreen, kWest, kBehindScreen, kOpenEast, kMate2}}) {
        CAPTURE(movement::vec(row.mate));
        CAPTURE(movement::vec(row.mate2));
        Stage stage({.spawns = 3}, plainConfig(3));
        senses::placeLooking(stage.world, kBot, row.bot, row.yaw);
        senses::placeLooking(stage.world, kMate, row.mate, kEast);
        senses::placeLooking(stage.world, kMate2, row.mate2, kEast);
        senses::placeLooking(stage.world, kEnemy, row.mate + kToEnemy, kEast);
        senses::placeLooking(stage.world, kEnemy2, row.mate2 + kToEnemy, kEast);
        players::kill(stage.world, kEnemy2 + 1);
        hit(stage, kMate, kEnemy);
        hit(stage, kMate2, kEnemy2);
        loopToFirstDecision(stage, kBot);

        REQUIRE(stage.squad.bot(kBot).beliefs().empty());
        REQUIRE(stage.squad.team.inFight(kMate));
        REQUIRE(stage.squad.team.inFight(kMate2));
        const float seconds = travelSeconds(stage.graph, row.bot, row.mate);
        const float seconds2 = travelSeconds(stage.graph, row.bot, row.mate2);
        REQUIRE((row.wanted == kMate2 ? seconds2 < seconds : seconds <= seconds2));
        REQUIRE(std::max(seconds, seconds2) <= kHelpSeconds);
        checkGoal(stage.squad.bot(kBot).goal(),
                  {GoalKind::Help, playerOf(stage.world, row.wanted).origin, row.wanted});
    }
}

// Decision 381, "the lowest age", and the lowest slot on a tie. The bot sees both enemies, and then
// they go behind it: at one time, or one of them 5 calls later.
TEST_CASE("bot: Chase takes the newest of two remembered enemies (table: 3 rows)") {
    struct Row {
        int callsOfEnemy; // in view
        int callsOfEnemy2;
        int wanted;
    };
    for (const Row &row : {Row{5, 10, kEnemy2}, Row{10, 5, kEnemy}, Row{5, 5, kEnemy}}) {
        CAPTURE(row.callsOfEnemy);
        CAPTURE(row.callsOfEnemy2);
        Stage stage({.spawns = 2}, plainConfig(2));
        senses::placeLooking(stage.world, kBot, kBotSpot, kEast);
        senses::placeLooking(stage.world, kMate, kMateSpot, kEast);
        senses::placeLooking(stage.world, kEnemy, kViewNorth, kWest);
        senses::placeLooking(stage.world, kEnemy2, kViewSouth, kWest);
        for (int call = 0; call <= 10; ++call) {
            if (call == row.callsOfEnemy) {
                senses::placeLooking(stage.world, kEnemy, kBehindNorth, kEast);
            }
            if (call == row.callsOfEnemy2) {
                senses::placeLooking(stage.world, kEnemy2, kBehindSouth, kEast);
            }
            loopStill(stage);
        }
        loopToFirstDecision(stage, kBot);
        const auto first = senses::beliefAbout(stage.squad.bot(kBot), kEnemy);
        const auto second = senses::beliefAbout(stage.squad.bot(kBot), kEnemy2);
        REQUIRE(first.has_value());
        REQUIRE(second.has_value());
        REQUIRE(second->age - first->age == row.callsOfEnemy - row.callsOfEnemy2);
        checkGoal(stage.squad.bot(kBot).goal(),
                  {GoalKind::Chase, row.wanted == kEnemy ? kViewNorth : kViewSouth, row.wanted});
    }
}

// Decision 381. A heard enemy is not a visible one, also in the call of the sound.
TEST_CASE("bot: an enemy that the bot only hears gives Chase and not Fight") {
    Stage stage({.spawns = 1}, plainConfig(1));
    senses::placeLooking(stage.world, kBot, kBotSpot, kEast);
    senses::placeLooking(stage.world, kEnemy, kBehindSouth, kWest);
    while (stage.world.state().tick + 1 < firstDecisionTick(kBot)) {
        loopStill(stage);
    }
    static_cast<void>(
        loop(stage, senses::holdStillBut(stage.world, kEnemy, shots::fireAlong(kWest))));
    REQUIRE(isDecisionCall(stage.world, kBot));
    REQUIRE(senses::hearsNow(stage.world, stage.squad.bot(kBot), kEnemy));
    checkGoal(
        stage.squad.bot(kBot).goal(),
        {GoalKind::Chase, senses::beliefAbout(stage.squad.bot(kBot), kEnemy)->position, kEnemy});
}

// Decision 380. The unlocked zone and Follow have one score, and the zone has the earlier row in
// PLAN 9. A bot with a lane takes the zone too: its post does not count after the unlock.
TEST_CASE("bot: on equal scores the earlier row of the table wins (table: 2 rows)") {
    REQUIRE(kZoneScoreUnlocked == kLanePostScore);
    for (const bool isEscort : {false, true}) {
        CAPTURE(isEscort);
        const int teamSize = isEscort ? 2 : 1;
        const int slot = isEscort ? kMate : kBot;
        Stage stage({.spawns = teamSize, .hasZone = true, .hasLanes = true},
                    zoneConfig(teamSize, kUnlockSoon), isEscort ? kBot : kNoHuman);
        REQUIRE((stage.squad.team.escortSlot() == slot) == isEscort);
        REQUIRE(stage.squad.team.post(slot).has_value() == !isEscort);
        loopToFirstDecision(stage, slot);
        REQUIRE(stage.squad.bot(slot).beliefs().empty());
        REQUIRE(stage.world.state().zoneUnlocked);
        checkGoal(stage.squad.bot(slot).goal(), {GoalKind::Zone, kZoneCentre, -1});
    }
}

// Decision 424. The bot walks to its post and waits there. It has the goal LanePost, and the factor
// for the current goal must not hold it there when the zone unlocks.
TEST_CASE("bot: the zone unlock ends the lane post with no contact") {
    constexpr int kUnlockTicks = 10 * kTickRate;
    Stage stage({.spawns = 1, .hasZone = true, .hasLanes = true}, zoneConfig(1, kUnlockTicks));
    const std::optional<glm::vec3> post = stage.squad.team.post(kBot);
    REQUIRE(post.has_value());
    loopToFirstDecision(stage, kBot);
    players::Commands cmds = senses::holdStill(stage.world);
    glm::vec3 lastSpot{0.0f}; // of the bot, before the unlock
    int otherGoals = 0;
    while (true) {
        cmds = loop(stage, cmds);
        if (stage.world.state().zoneUnlocked) {
            break;
        }
        lastSpot = playerOf(stage.world, kBot).origin;
        otherGoals += stage.squad.bot(kBot).goal().kind == GoalKind::LanePost ? 0 : 1;
    }
    CHECK(otherGoals == 0);
    const int claim = stage.squad.team.claim(kBot);
    REQUIRE(nav::isNode(stage.graph, claim));
    const glm::vec3 node = stage.graph.nodes[static_cast<std::size_t>(claim)].origin;
    CHECK(glm::distance(lastSpot, node) <= kNavCellSize);

    while (!isDecisionCall(stage.world, kBot)) {
        cmds = loop(stage, cmds);
    }
    REQUIRE(stage.squad.bot(kBot).beliefs().empty());
    checkGoal(stage.squad.bot(kBot).goal(), {GoalKind::Zone, kZoneCentre, -1});
}

// Decision 386. The bot saw the enemy on the block. The node nearest to that belief is on the block
// too, where no path leads, so the bot claims a node beside the block.
TEST_CASE("bot: a decision claims no node that the bot cannot reach") {
    BlockRoom room(kNoHuman);
    static_cast<void>(room.loop(senses::holdStill(room.world)));
    senses::placeLooking(room.world, kBot, {0.0f, 0.0f, kFloorOriginZ}, kEast);
    senses::placeLooking(room.world, kEnemy, kOnBlock, kWest);
    static_cast<void>(room.loop(senses::holdStill(room.world)));
    REQUIRE(senses::seesNow(room.world, room.squad.bot(kBot), kEnemy));
    senses::placeLooking(room.world, kEnemy, {-576.0f, -128.0f, kFloorOriginZ}, kEast);
    room.loopStillToDecision(kBot);
    checkGoal(room.squad.bot(kBot).goal(), {GoalKind::Chase, kOnBlock, kEnemy});

    const std::vector<float> times = room.timesFrom(kBot);
    const int nearest = nearestNavNode(room.graph, kOnBlock);
    REQUIRE(times[static_cast<std::size_t>(nearest)] == kNavUnreachable);
    // The teammate saw the enemy too, and it claimed its node first.
    const std::vector<int> claimed{room.squad.team.claim(kMate)};
    REQUIRE(nav::isNode(room.graph, claimed.front()));
    CHECK(room.squad.team.claim(kBot) == freeNodeNear(room.graph, kOnBlock, claimed, times));
}

// Decision 393. The human stands on the block, where no path leads.
TEST_CASE("bot: the escort goes as near as it can to a human that it cannot reach") {
    BlockRoom room(kBot);
    players::Commands cmds = room.loop(senses::holdStill(room.world));
    REQUIRE(room.squad.team.escortSlot() == kMate);
    senses::placeLooking(room.world, kBot, kOnBlock, kEast);
    const std::vector<float> times = room.timesFrom(kMate);
    const int nearest = nearestNavNode(room.graph, kOnBlock);
    REQUIRE(times[static_cast<std::size_t>(nearest)] == kNavUnreachable);
    const auto gap = [&] { return senses::distanceBetween(room.world, kMate, kBot); };
    REQUIRE(gap() > kEscortDistance);
    for (int call = 0; call < 10 * kTickRate && gap() > kEscortDistance; ++call) {
        cmds = room.loop(cmds);
    }
    checkGoal(room.squad.bot(kMate).goal(), {GoalKind::Follow, kOnBlock, kBot});
    CHECK(gap() <= kEscortDistance);
}

// Decision 394. The human of slot 0 runs east, straight at a bot that stands still.
TEST_CASE("bot: a standing bot steps out of the way of the human (table: 3 rows)") {
    constexpr int kHuman = 0;
    constexpr int kTeamSize = 3;
    constexpr glm::vec3 kStandSpot{-320.0f, 0.0f, kFloorOriginZ};
    struct Row {
        int slot; // slot 1 is the escort
        GoalKind kind;
    };
    for (const Row &row :
         {Row{1, GoalKind::Follow}, Row{2, GoalKind::Hold}, Row{2, GoalKind::Fight}}) {
        CAPTURE(row.kind);
        Stage stage({.spawns = kTeamSize}, plainConfig(kTeamSize), kHuman);
        senses::placeLooking(stage.world, kHuman, kBotSpot, kEast);
        senses::placeLooking(stage.world, row.slot, kStandSpot, kNorth);
        senses::placeLooking(stage.world, 3 - row.slot, {-640.0f, -128.0f, kFloorOriginZ}, kEast);
        const bool isFight = row.kind == GoalKind::Fight;
        senses::placeLooking(stage.world, kEnemy,
                             isFight ? kStandSpot + glm::vec3(0.0f, 192.0f, 0.0f)
                                     : glm::vec3(-640.0f, 128.0f, kFloorOriginZ),
                             kEast);
        players::kill(stage.world, kEnemy2);
        players::kill(stage.world, kEnemy2 + 1);
        loopToDecision(stage, row.slot);
        REQUIRE(stage.squad.bot(row.slot).goal().kind == row.kind);
        const bool isOnItsSpot = playerOf(stage.world, row.slot).origin == kStandSpot;
        REQUIRE(isOnItsSpot);

        players::Commands cmds = senses::holdStill(stage.world);
        for (int call = 0; call < 3 * kTickRate / 2; ++call) {
            senses::cmdOf(cmds, kHuman) = players::forwardCmd(kEast);
            cmds = loop(stage, cmds);
        }
        CHECK(playerOf(stage.world, kHuman).origin.x > kStandSpot.x + kYieldStripLength);
        CHECK(std::abs(playerOf(stage.world, row.slot).origin.y) > kYieldStripWidth * 0.5f);
    }
}

// Decision 551. A bot that stands keeps the path of its last way. When its enemy dies right before
// a decision, it knows no enemy, but it does not travel yet.
TEST_CASE("bot: traverse waits until the bot walks again after a fight") {
    constexpr int kHuman = 0;
    constexpr int kEscort = 1;
    constexpr std::int32_t kLongCooldown = 1'000'000;
    const skills::Skill sprint = roster::sprint();
    REQUIRE(sprint.row().botTrigger == BotTrigger::Traverse);
    MatchConfig config = plainConfig(2);
    config.skillsOn = true;
    config.characters[kEscort] = sprint.character;
    Stage stage({.spawns = 2}, config, kHuman);
    // The same round start again, with a sure skill use.
    REQUIRE(difficultyRow(kMaxDifficulty).skillUse == 1.0f);
    stage.squad.team.reset(rounds::kTeamA, kMaxDifficulty, kSeed, kHuman);
    players::loadWorld(stage.world, stage.map, config, kSeed);
    loopStill(stage);
    const auto setCooldown = [&](std::int32_t ticks) {
        shots::editPlayer(stage.world, kEscort, [&](PlayerState &player) {
            player.cooldowns.fill(kLongCooldown);
            player.cooldowns[sprint.index()] = ticks;
        });
    };
    // The bot follows the human, which is more than `t1` away.
    senses::placeLooking(stage.world, kEscort, {-600.0f, 0.0f, kFloorOriginZ}, kEast);
    senses::placeLooking(stage.world, kHuman, {640.0f, 0.0f, kFloorOriginZ}, kEast);
    setCooldown(kLongCooldown);
    loopToDecision(stage, kEscort);
    loopToDecision(stage, kEscort);
    REQUIRE(stage.squad.bot(kEscort).goal().kind == GoalKind::Follow);

    senses::placeLooking(stage.world, kEnemy, {-400.0f, 128.0f, kFloorOriginZ}, kWest);
    loopToDecision(stage, kEscort);
    REQUIRE(stage.squad.bot(kEscort).goal().kind == GoalKind::Fight);
    do {
        loopStill(stage);
    } while (!isDecisionCall(stage.world, kEscort + 1));
    players::kill(stage.world, kEnemy);
    setCooldown(0);
    const auto pressesInNextCall = [&] {
        const players::Commands cmds = loop(stage, senses::holdStill(stage.world));
        REQUIRE(isDecisionCall(stage.world, kEscort));
        REQUIRE(stage.squad.bot(kEscort).beliefs().empty());
        REQUIRE(stage.squad.bot(kEscort).goal().kind == GoalKind::Follow);
        return (cmds[kEscort].buttons & sprint.button()) != 0;
    };
    CHECK_FALSE(pressesInNextCall());
    loopStill(stage, kDecisionTicks - 1);
    CHECK(pressesInNextCall()); // it walks
}
