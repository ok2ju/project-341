#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/bot_team.h"
#include "bots/perception.h"
#include "map/map.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "senses.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <string>

using namespace p341;
using namespace senses;

// Criterion R8, the bot. The enemy stands 128 units east of the origin of the map and fires on, so
// each bot of the table has an enemy to see and to hear: slot 1 is not in the match, and its
// state has the origin (0, 0, 0) and the view to the east. The bot of slot 0 is the contrast.
TEST_CASE("refusal: a bot with no reset or with a slot that has no player holds no beliefs") {
    const MapData map = shots::arena();
    World world;
    shots::startPlaying(world, map, neutralMatchConfig());
    shots::placeDuel(world);
    look(world, kBot, 0.0f);
    REQUIRE_FALSE(players::playerOf(world, kMate).active);

    struct Row {
        const char *name;
        bool hasReset;
        int slot;
    };
    const std::array<Row, 4> rows = {{
        {"no reset", false, 0},
        {"slot -1", true, -1},
        {"slot 10", true, kMaxPlayers},
        {"an inactive slot", true, kMate},
    }};
    std::array<Bot, 4> bots;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        CAPTURE(rows[i].name);
        CHECK(bots[i].beliefs().empty()); // before `reset`
        if (rows[i].hasReset) {
            bots[i].reset(rows[i].slot, kSeed);
        }
        CHECK(bots[i].beliefs().empty()); // after `reset`
    }
    Mind contrast;

    std::array<int, 4> beliefCalls{};
    int unseenCalls = 0;
    int sounds = 0;
    for (int call = 1; call <= kTickRate / 5; ++call) {
        // The shot of the enemy goes north.
        world.tick(holdStillBut(world, kEnemy, shots::fireAlong(90.0f)));
        sounds += players::eventCount(world, EventType::WeaponFire, kEnemy);
        sense(world, contrast);
        unseenCalls += seesNow(world, contrast.bot, kEnemy) ? 0 : 1;
        for (std::size_t i = 0; i < rows.size(); ++i) {
            static_cast<void>(bots[i].think(world, noGraph(), contrast.team));
            beliefCalls[i] += bots[i].beliefs().empty() ? 0 : 1;
        }
    }
    REQUIRE(sounds > 0);
    REQUIRE(unseenCalls == 0);
    for (std::size_t i = 0; i < rows.size(); ++i) {
        CAPTURE(rows[i].name);
        const std::string beliefs = text(bots[i]);
        CAPTURE(beliefs);
        CHECK(beliefCalls[i] == 0);
    }

    // `reset` leaves no belief behind.
    contrast.bot.reset(kBot, kSeed);
    CHECK(contrast.bot.beliefs().empty());
}

// Criterion R8, the team. Slot 0 hits slot 5 in call 1. The two teams with a reset are the
// contrast: they hold the fight in every call.
TEST_CASE("refusal: inFight is false for a slot outside 0 to 9 and for a team with no reset") {
    const MapData map = shots::arena();
    World world;
    shots::startPlaying(world, map, neutralMatchConfig());
    shots::placeDuel(world);
    look(world, kBot, 0.0f);

    Teams teams;
    BotTeam noReset;
    CHECK_FALSE(noReset.inFight(kBot));
    int lostCalls = 0;
    int wrongCalls = 0;
    for (int call = 1; call <= kTickRate / 5; ++call) {
        update(world, call == 1 ? hitCmds(world, kBot, kEnemy) : holdStill(world), teams);
        noReset.update(world, noGraph());
        if (call == 1) {
            REQUIRE(hasDamage(world, kEnemy, kBot));
        }
        lostCalls += teams.a.inFight(kBot) && teams.b.inFight(kEnemy) ? 0 : 1;
        const bool isWrong = teams.a.inFight(-1) || teams.a.inFight(kMaxPlayers) ||
                             teams.b.inFight(-1) || teams.b.inFight(kMaxPlayers) ||
                             noReset.inFight(kBot) || noReset.inFight(kEnemy) ||
                             noReset.inFight(-1) || noReset.inFight(kMaxPlayers);
        wrongCalls += isWrong ? 1 : 0;
    }
    REQUIRE(lostCalls == 0);
    CHECK(wrongCalls == 0);
}
