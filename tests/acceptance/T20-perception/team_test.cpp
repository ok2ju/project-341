#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/bot_team.h"
#include "bots/perception.h"
#include "map/map.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "senses.h"

#include <glm/glm.hpp>

#include <string>

using namespace p341;
using namespace senses;

namespace {

// True when a slot that no hit names is in a fight, or a slot is in a fight for the other team.
bool hasWrongFight(const Teams &teams) {
    return teams.a.inFight(kMate) || teams.b.inFight(kEnemy2) || teams.a.inFight(kEnemy) ||
           teams.b.inFight(kBot) || teams.a.inFight(kEnemy2) || teams.b.inFight(kMate);
}

// The two slots of the hit, each read from its own team.
bool areBothInFight(const Teams &teams) { return teams.a.inFight(kBot) && teams.b.inFight(kEnemy); }
bool isNeitherInFight(const Teams &teams) {
    return !teams.a.inFight(kBot) && !teams.b.inFight(kEnemy);
}

} // namespace

// Criterion A5 (owner answer 2). Bot 0 and the enemy stand west of the wall. Bot 1 stands east of
// it, with the wall between it and both of them, and outside the radius of the shot of the enemy.
// So bot 1 can know the enemy only from its team.
TEST_CASE("team: a bot knows its teammates through walls and enemy information is not shared") {
    const MapData map = shots::wallMap();
    World world;
    shots::startPlaying(world, map, twoPerTeam());
    placeLooking(world, kBot, {-640.0f, 0.0f, 24.0f}, 180.0f);
    placeLooking(world, kMate, {128.0f, 0.0f, 24.0f}, 180.0f);
    placeLooking(world, kEnemy, {-896.0f, 0.0f, 24.0f}, 0.0f);

    BotTeam team;
    team.reset(rounds::kTeamA, kDifficulty, kSeed, kNoHuman);
    Bot bot;
    Bot mate;
    bot.reset(kBot, kSeed);
    mate.reset(kMate, kSeed);
    const auto loopBoth = [&](const players::Commands &cmds) {
        world.tick(cmds);
        team.update(world, noGraph());
        static_cast<void>(bot.think(world, noGraph(), team));
        static_cast<void>(mate.think(world, noGraph(), team));
    };

    // The enemy damages slot 0.
    loopBoth(hitCmds(world, kEnemy, kBot));
    REQUIRE(hasDamage(world, kBot, kEnemy));
    REQUIRE_FALSE(hasClearRay(world, kMate, kBot));
    REQUIRE_FALSE(hasClearRay(world, kMate, kEnemy));
    REQUIRE(distanceBetween(world, kMate, kEnemy) > hearingRadius(EventType::WeaponFire));
    {
        const std::string beliefs = text(bot) + " and " + text(mate);
        CAPTURE(beliefs);
        // The team of bot 1 knows the fight of slot 0, with the wall between them.
        CHECK(team.inFight(kBot));
        CHECK_FALSE(team.inFight(kMate));
        CHECK(seesNow(world, bot, kEnemy));
        CHECK(bot.beliefs().size() == 1U);
        CHECK(mate.beliefs().empty());
    }

    // The same holds while the enemy fires on.
    int wrongCalls = 0;
    for (int call = 1; call <= kTickRate / 5; ++call) {
        loopBoth(hitCmds(world, kEnemy, kBot));
        const bool isRight =
            seesNow(world, bot, kEnemy) && bot.beliefs().size() == 1U && mate.beliefs().empty();
        wrongCalls += isRight ? 0 : 1;
    }
    REQUIRE(players::playerOf(world, kBot).alive);
    CHECK(wrongCalls == 0);

    // The teammate comes into the clear view of bot 0, looks at it and fires. Each of the two
    // sees and hears the other one.
    placeLooking(world, kMate, {-768.0f, 128.0f, 24.0f}, -45.0f);
    loopBoth(holdStillBut(world, kMate, shots::fireAlong(-45.0f)));
    REQUIRE(hasEvent(world, EventType::WeaponFire, kMate));
    REQUIRE(viewAngle(world, kBot, kMate) <= kViewHalfAngle);
    REQUIRE(hasClearRay(world, kBot, kMate));
    REQUIRE(viewAngle(world, kMate, kBot) <= kViewHalfAngle);
    REQUIRE(hasClearRay(world, kMate, kBot));
    const std::string beliefs = text(bot) + " and " + text(mate);
    CAPTURE(beliefs);
    CHECK_FALSE(namesTeam(bot, rounds::kTeamA));
    CHECK_FALSE(namesTeam(mate, rounds::kTeamA));
    CHECK(seesNow(world, bot, kEnemy));
    CHECK(bot.beliefs().size() == 1U);
}

// Criterion A6 (decision 134, decision 129). Call 1 is the `update` that reads the Damage event.
// Every call is checked, not only the last one.
TEST_CASE("fight: a player is in a fight for kFightTicks calls after it deals or takes damage") {
    const MapData map = shots::arena();
    World world;
    shots::startPlaying(world, map, twoPerTeam());
    shots::placeDuel(world);
    look(world, kBot, 0.0f);
    Teams teams;
    REQUIRE(isNeitherInFight(teams));

    SUBCASE("one hit") {
        players::BrokenTicks wrong;
        players::BrokenTicks others;
        bool isInFightAtEnd = false;   // in call kFightTicks
        bool isInFightAfterEnd = true; // in call kFightTicks + 1
        for (int call = 1; call <= kFightTicks + 10; ++call) {
            update(world, call == 1 ? hitCmds(world, kBot, kEnemy) : holdStill(world), teams);
            REQUIRE(hasDamage(world, kEnemy, kBot) == (call == 1));
            const bool isWanted = call <= kFightTicks;
            wrong.add(call, isWanted ? !areBothInFight(teams) : !isNeitherInFight(teams));
            others.add(call, hasWrongFight(teams));
            if (call == kFightTicks) {
                isInFightAtEnd = areBothInFight(teams);
            }
            if (call == kFightTicks + 1) {
                isInFightAfterEnd = !isNeitherInFight(teams);
            }
        }
        CAPTURE(wrong.firstTick);
        CAPTURE(others.firstTick);
        CHECK(wrong.count == 0);
        CHECK(others.count == 0);
        CHECK(isInFightAtEnd);
        CHECK_FALSE(isInFightAfterEnd);
    }

    SUBCASE("a shot that misses starts no fight") {
        players::BrokenTicks wrong;
        for (int call = 1; call <= kFightTicks; ++call) {
            // The shot of call 1 goes west, away from the enemy.
            update(world,
                   call == 1 ? holdStillBut(world, kBot, shots::fireAlong(180.0f))
                             : holdStill(world),
                   teams);
            if (call == 1) {
                REQUIRE(hasEvent(world, EventType::WeaponFire, kBot));
                REQUIRE(shots::eventsOf(world, EventType::Damage).empty());
            }
            wrong.add(call, !isNeitherInFight(teams) || hasWrongFight(teams));
        }
        CAPTURE(wrong.firstTick);
        CHECK(wrong.count == 0);
    }

    SUBCASE("a second hit starts the time again") {
        const int secondHit = (kFightTicks / 2) + 1;
        const int lastCall = secondHit + kFightTicks - 1; // the last call in a fight
        players::BrokenTicks wrong;
        for (int call = 1; call <= lastCall + 10; ++call) {
            const bool isHit = call == 1 || call == secondHit;
            update(world, isHit ? hitCmds(world, kBot, kEnemy) : holdStill(world), teams);
            REQUIRE(hasDamage(world, kEnemy, kBot) == isHit);
            const bool isWanted = call <= lastCall;
            wrong.add(call, isWanted ? !areBothInFight(teams) : !isNeitherInFight(teams));
        }
        CAPTURE(wrong.firstTick);
        CHECK(wrong.count == 0);
    }
}

// Criterion R6 (decision 43). The hit is in call 1. The fight holds in every call before the round
// start, also in the call of the RoundEnd event, and the round start comes long before
// kFightTicks calls.
TEST_CASE("fight: a round start ends every fight") {
    const MapData map = shots::arena();
    for (const RoundStartRow &row : roundStartRows()) {
        CAPTURE(row.name);
        const MatchConfig config = roundStartConfig(row);
        World world;
        shots::startPlaying(world, map, config);
        shots::placeDuel(world);
        look(world, kBot, 0.0f);

        Teams teams;
        players::BrokenTicks ended;
        bool wasInFight = false;
        bool isStarted = false;
        for (int call = 1; call <= kMostRoundCalls && !isStarted; ++call) {
            if (row.isLoad && call == kLoadCall) {
                players::loadWorld(world, map, config);
            }
            update(world, call == 1 ? hitCmds(world, kBot, kEnemy) : holdStill(world), teams);
            if (call == 1) {
                REQUIRE(hasDamage(world, kEnemy, kBot));
            }
            isStarted = hasRoundStart(world);
            if (!isStarted) {
                wasInFight = areBothInFight(teams);
                ended.add(call, !wasInFight);
            }
        }
        CAPTURE(ended.firstTick);
        REQUIRE(isStarted);
        REQUIRE(wasInFight);
        CHECK(ended.count == 0);
        CHECK(isNeitherInFight(teams));

        // The next call starts no fight again.
        update(world, holdStill(world), teams);
        CHECK(isNeitherInFight(teams));
    }
}
