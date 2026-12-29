#include "botskills.h"

#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/bot_team.h"
#include "bots/gunner.h"
#include "bots/nav_graph.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/world_state.h"

#include "acceptance/T21-decisions-and-round-plan/decide.h"

#include <glm/glm.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

using namespace p341;
using namespace botskills;

namespace {

constexpr float kHurt = static_cast<float>(kRetreatHealth - 1);

const decide::Field kOpen{.spawns = kTeamSize};
// The spawn point 0 of each side stands in a cell that no path leaves.
const decide::Field kWithCell{.spawns = kTeamSize, .hasClosedSpawn = true};

glm::vec3 behind() { return botSpot() + glm::vec3(-64.0f, 128.0f, 0.0f); }

// Team A with a bot in every slot but the human. The bot of slot 0 is hurt and stands on `botSpot`
// with the view to the east. Its teammates have full health, and every other player stands on its
// spawn point, out of view. The skills are off: a retreat does not read them.
struct Scene {
    decide::Stage stage;

    Scene(const decide::Field &newField, const MatchConfig &config, int human = decide::kNoHuman)
        : stage(newField, config, human) {
        senses::placeLooking(world(), kBot, botSpot(), decide::kEast);
        setHealth(world(), kBot, kHurt);
    }

    World &world() { return stage.world; }

    BotGoal decided() {
        decide::loopToFirstDecision(stage, kBot);
        return stage.squad.bot(kBot).goal();
    }
};

MatchConfig teamConfig(std::uint8_t bot, std::uint8_t mate, std::uint8_t mate2) {
    MatchConfig config = armedConfig(bot);
    config.characters[kMate] = mate;
    config.characters[kMate2] = mate2;
    return config;
}

} // namespace

// Criterion A6, decision 378, PLAN 9 "Retreat to teammates".
TEST_CASE("retreat: a hurt bot goes to the living Mast of its team (table: 5 rows)") {
    const std::uint8_t bolt = loadout::bolt();
    const std::uint8_t mast = loadout::mast();
    // A visible enemy scores less than a retreat at this health, and the zone and Hold do too.
    REQUIRE(kFightScoreBase + (kFightScoreHealth * kHurt / kFullHealth) < kRetreatScore);
    struct Row {
        std::string name;
        MatchConfig config;
        int human;
        std::function<void(World &)> change;
        int wanted;
    };
    const auto mateBehind = [](World &world) { players::placeOnGround(world, kMate, behind()); };
    const std::vector<Row> rows{
        {"behind the bot", teamConfig(bolt, mast, bolt), decide::kNoHuman, mateBehind, kMate},
        {"with a visible enemy", teamConfig(bolt, mast, bolt), decide::kNoHuman,
         [&](World &world) {
             mateBehind(world);
             senses::placeLooking(world, kEnemy, ahead(256.0f), decide::kWest);
         },
         kMate},
        {"the higher slot after a Bolt that is nearer", teamConfig(bolt, bolt, mast),
         decide::kNoHuman,
         [&](World &world) {
             mateBehind(world);
             players::placeOnGround(world, kMate2, ahead(300.0f));
         },
         kMate2},
        {"the human", teamConfig(bolt, mast, bolt), kMate, mateBehind, kMate},
        {"a bot that is a Mast too", teamConfig(mast, mast, bolt), decide::kNoHuman, mateBehind,
         kMate},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        Scene scene(kOpen, row.config, row.human);
        row.change(scene.world());
        const BotGoal goal = scene.decided();
        const glm::vec3 origin = playerOf(scene.world(), row.wanted).origin;
        decide::checkGoal(goal, {GoalKind::Retreat, origin, row.wanted});
        // "The bot claims a node near the target".
        const int node = scene.stage.squad.team.claim(kBot);
        REQUIRE(nav::isNode(scene.stage.graph, node));
        CHECK(glm::distance(nav::originOf(scene.stage.graph, node), origin) <=
              2.0f * kClaimSpacing);
    }
}

// Criterion A6, night choice 10. The teammate behind the screen is nearer in a straight line, has
// the lower slot and a longer way.
TEST_CASE("retreat: the nearest teammate is the one with the shortest travel time") {
    Scene scene(kOpen, teamConfig(loadout::bolt(), loadout::mast(), loadout::mast()));
    const glm::vec3 bot = spot(-700.0f);
    const glm::vec3 behindScreen = spot(-840.0f);
    const glm::vec3 open = spot(-500.0f);
    senses::placeLooking(scene.world(), kBot, bot, decide::kEast);
    players::placeOnGround(scene.world(), kMate, behindScreen);
    players::placeOnGround(scene.world(), kMate2, open);
    REQUIRE(glm::distance(bot, behindScreen) < glm::distance(bot, open));
    REQUIRE(decide::travelSeconds(scene.stage.graph, bot, open) <
            decide::travelSeconds(scene.stage.graph, bot, behindScreen));
    decide::checkGoal(scene.decided(), {GoalKind::Retreat, open, kMate2});
}

// Criterion A6, the refusals. No other goal scores on this field, so the bot holds.
TEST_CASE("retreat: no retreat without a teammate that can heal (table: 6 rows)") {
    const std::uint8_t bolt = loadout::bolt();
    const std::uint8_t mast = loadout::mast();
    const auto mateBehind = [](World &world) { players::placeOnGround(world, kMate, behind()); };
    MatchConfig enemyMast = teamConfig(bolt, bolt, bolt);
    for (int slot = kEnemy; slot < kEnemy + kTeamSize; ++slot) {
        enemyMast.characters[slot] = mast;
    }
    struct Row {
        std::string name;
        decide::Field field;
        MatchConfig config;
        std::function<void(World &)> change;
    };
    const std::vector<Row> rows{
        {"Bolt only", kOpen, teamConfig(bolt, bolt, bolt), mateBehind},
        {"a dead Mast", kOpen, teamConfig(bolt, mast, bolt),
         [&](World &world) {
             mateBehind(world);
             players::kill(world, kMate);
         }},
        {"a Mast on the enemy team", kOpen, enemyMast, mateBehind},
        {"health at kRetreatHealth", kOpen, teamConfig(bolt, mast, bolt),
         [&](World &world) {
             mateBehind(world);
             setHealth(world, kBot, static_cast<float>(kRetreatHealth));
         }},
        {"the bot is the only Mast", kOpen, teamConfig(mast, bolt, bolt), mateBehind},
        {"no path leads to the Mast", kWithCell, teamConfig(bolt, mast, bolt),
         [](World &world) { players::placeOnGround(world, kMate, decide::spawnSpot(0, 0)); }},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        Scene scene(row.field, row.config);
        row.change(scene.world());
        CHECK(scene.decided().kind == GoalKind::Hold);
    }
}

// Criterion R12, night choice 11. The bot has a target and a weapon that makes a bot stop, and it
// walks on. The rifle has a far target, and a bot that moves does not zoom (R10).
TEST_CASE("retreat: a bot walks to its teammate with an enemy in view (table: 2 rows)") {
    constexpr float kArrived = 100.0f;
    constexpr int kRunCalls = 3 * kTickRate;
    struct Row {
        std::string name;
        std::uint8_t character;
        std::uint8_t hand;
        float enemyDistance;
    };
    for (const Row &row :
         {Row{"the base weapon", kNone, kBaseSlot, 500.0f},
          Row{"the long rifle", loadout::mast(), kSignatureSlot, kZoomDistance + 300.0f}}) {
        CAPTURE(row.name);
        Duel duel(field(), teamConfig(row.character, loadout::mast(), kNone), decide::kDifficulty);
        setUp(duel);
        loadout::takeInHand(duel.world, row.hand, kBot);
        REQUIRE(loadout::rowOf(row.character, row.hand).spreadMove > kStopSpreadMove);
        setHealth(duel.world, kBot, kHurt);
        players::placeOnGround(duel.world, kMate, ahead(500.0f) + glm::vec3(0.0f, 200.0f, 0.0f));
        duel.show(kEnemy, ahead(row.enemyDistance) + glm::vec3(0.0f, -150.0f, 0.0f));
        const glm::vec3 mate = playerOf(duel.world, kMate).origin;
        const float start = glm::distance(duel.player().origin, mate);
        while (duel.bot.goal().kind != GoalKind::Retreat) {
            play(duel);
            REQUIRE(duel.world.state().tick < static_cast<std::uint64_t>(3 * kDecisionTicks));
        }
        REQUIRE(duel.bot.goal().slot == kMate);
        int stillCalls = 0;
        int zoomCalls = 0;
        int targetCalls = 0;
        float distance = start;
        for (int call = 0; call < kRunCalls && distance > kArrived; ++call) {
            REQUIRE(duel.bot.goal().kind == GoalKind::Retreat);
            stillCalls += follow::moves(duel.cmd) ? 0 : 1;
            zoomCalls += gunfight::holds(duel.cmd, kButtonZoom) ? 1 : 0;
            targetCalls += duel.gunner().target() == kEnemy ? 1 : 0;
            play(duel);
            distance = glm::distance(duel.player().origin, mate);
        }
        CAPTURE(distance);
        CHECK(distance <= kArrived);
        CHECK(stillCalls == 0);
        CHECK(zoomCalls == 0);
        CHECK(targetCalls > 0);
    }
}
