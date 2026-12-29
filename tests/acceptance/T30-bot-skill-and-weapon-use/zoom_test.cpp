#include "botskills.h"

#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/gunner.h"
#include "sim/limits.h"
#include "sim/weapon.h"
#include "sim/world_state.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

using namespace p341;
using namespace botskills;

namespace {

constexpr int kDifficulty = decide::kDifficulty;

WeaponRow rifle() { return loadout::rowOf(loadout::mast(), kSignatureSlot); }

bool hasZoom(const Duel &duel) { return gunfight::holds(duel.cmd, kButtonZoom); }
bool hasFire(const Duel &duel) { return gunfight::holds(duel.cmd, kButtonFire); }

// The bot stands with the weapon of `hand` and full magazines. The skills are off.
Duel zoomDuel(std::uint8_t character, std::uint8_t hand) {
    Duel duel(field(), armedConfig(character), kDifficulty);
    setUp(duel);
    loadout::takeInHand(duel.world, hand, kBot);
    return duel;
}

} // namespace

// Criterion R10, PLAN 9 "The bot zooms", night choice 9. A shot ends the zoom, so the bot has to
// wait for the zoom before each shot.
TEST_CASE("zoom: a bot with the long rifle fires every shot at a far target zoomed") {
    constexpr int kFewestShots = 3;
    const WeaponRow row = rifle();
    REQUIRE(row.zoomFov > 0.0f);
    Duel duel = zoomDuel(loadout::mast(), kSignatureSlot);
    duel.show(kEnemy, ahead(kZoomDistance + 100.0f));
    const int reaction = difficultyRow(kDifficulty).reactionTicks;
    const int calls = reaction + ((kFewestShots + 1) * (row.fireInterval + kTickRate));
    int shotCount = 0;
    int earlyZoom = 0;
    int unzoomedFire = 0;
    for (int call = 0; call < calls && shotCount < row.magazine - 1; ++call) {
        play(duel);
        REQUIRE(duel.sees(kEnemy));
        earlyZoom += hasZoom(duel) && call < reaction ? 1 : 0;
        shotCount += gunfight::hasFired(duel.world, kBot) ? 1 : 0;
        unzoomedFire += hasFire(duel) && !duel.player().zoomed ? 1 : 0;
    }
    CHECK(shotCount >= kFewestShots);
    CHECK(earlyZoom == 0);
    CHECK(unzoomedFire == 0);
}

// Criterion R10, the limit of the distance. At the limit the bot fires with no zoom.
TEST_CASE("zoom: a bot zooms beyond kZoomDistance and not at it (table: 2 rows)") {
    REQUIRE(rifle().botRangeMin <= kZoomDistance);
    for (const bool isBeyond : {true, false}) {
        CAPTURE(isBeyond);
        Duel duel = zoomDuel(loadout::mast(), kSignatureSlot);
        duel.show(kEnemy, ahead(kZoomDistance + (isBeyond ? 1.0f : 0.0f)));
        int zoomCalls = 0;
        int shotCount = 0;
        for (int call = 0; call < 3 * kTickRate; ++call) {
            play(duel);
            REQUIRE(duel.sees(kEnemy));
            const glm::vec3 way = playerOf(duel.world, kEnemy).origin - duel.player().origin;
            REQUIRE(glm::length(way) == kZoomDistance + (isBeyond ? 1.0f : 0.0f));
            zoomCalls += hasZoom(duel) ? 1 : 0;
            shotCount += gunfight::hasFired(duel.world, kBot) ? 1 : 0;
        }
        CHECK((zoomCalls > 0) == isBeyond);
        CHECK(shotCount > 0);
    }
}

// Criterion R10, the refusals. Every call has the state of its row: the commands are dropped, and
// `keep` sets the state after the tick, before the bot thinks. The first two rows are the contrast.
TEST_CASE("zoom: no zoom button when a condition is false (table: 10 rows)") {
    struct Row {
        std::string name;
        std::uint8_t character;
        std::uint8_t hand;
        std::function<void(PlayerState &)> keep;
        bool hasEnemy;
        bool isZoom;
    };
    const auto nothing = [](PlayerState &) {};
    const auto speed = [](float units) {
        return [units](PlayerState &player) { player.velocity = {0.0f, units, 0.0f}; };
    };
    const std::uint8_t mast = loadout::mast();
    const std::vector<Row> rows{
        {"the long rifle at rest", mast, kSignatureSlot, nothing, true, true},
        {"at kSpreadSpeedMin", mast, kSignatureSlot, speed(kSpreadSpeedMin), true, true},
        {"above kSpreadSpeedMin", mast, kSignatureSlot, speed(kSpreadSpeedMin + 1.0f), true, false},
        {"the base weapon with no character", kNone, kBaseSlot, nothing, true, false},
        {"the base weapon of Mast with no rifle ammunition", mast, kBaseSlot,
         [](PlayerState &player) {
             player.magazine[1] = 0;
             player.reserve[1] = 0;
         },
         true, false},
        {"the base weapon of Bolt", loadout::bolt(), kBaseSlot, nothing, true, false},
        {"the scatter gun", loadout::bolt(), kSignatureSlot, nothing, true, false},
        {"no target", mast, kSignatureSlot, nothing, false, false},
        {"a reload runs", mast, kSignatureSlot,
         [](PlayerState &player) {
             player.magazine[1] = 1;
             player.reloadTimer = rifle().reloadTicks;
             player.grounded = false; // it does not strafe then, so the reload alone decides
         },
         true, false},
        {"a switch to the rifle runs", mast, kBaseSlot,
         [](PlayerState &player) {
             player.pendingSlot = kSignatureSlot;
             player.switchTimer = kSwitchTicks;
         },
         true, false},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        Duel duel = zoomDuel(row.character, row.hand);
        if (row.hasEnemy) {
            duel.show(kEnemy, ahead(kZoomDistance + 100.0f));
        }
        duel.loopStill(difficultyRow(kDifficulty).reactionTicks + 1);
        REQUIRE((duel.gunner().target() == kEnemy) == row.hasEnemy);
        int zoomCalls = 0;
        for (int call = 0; call < kDecisionTicks; ++call) {
            duel.world.tick(senses::holdStill(duel.world));
            duel.team.update(duel.world, duel.place.graph);
            shots::editPlayer(duel.world, kBot, row.keep);
            duel.cmd = duel.bot.think(duel.world, duel.place.graph, duel.team);
            zoomCalls += hasZoom(duel) ? 1 : 0;
        }
        CHECK(zoomCalls == (row.isZoom ? kDecisionTicks : 0));
    }
}

// Criterion R10, "the command has no movement". The bot retreats, so it walks with a far target.
// Its commands are dropped, so its speed is 0 on every call and only the command says that it
// moves.
TEST_CASE("zoom: no zoom button in a command that moves the bot") {
    Duel duel(field(), armedConfig(loadout::mast(), loadout::mast()), kDifficulty);
    setUp(duel);
    loadout::takeInHand(duel.world, kSignatureSlot, kBot);
    setHealth(duel.world, kBot, static_cast<float>(kRetreatHealth - 1));
    players::placeOnGround(duel.world, kMate, ahead(500.0f) + glm::vec3(0.0f, 200.0f, 0.0f));
    duel.show(kEnemy, ahead(kZoomDistance + 100.0f));
    duel.loopStill(difficultyRow(kDifficulty).reactionTicks + kDecisionTicks);
    int zoomCalls = 0;
    for (int call = 0; call < kDecisionTicks; ++call) {
        duel.loopStill();
        REQUIRE(duel.gunner().target() == kEnemy);
        REQUIRE(duel.bot.goal().kind == GoalKind::Retreat);
        REQUIRE(follow::moves(duel.cmd));
        REQUIRE(gunfight::speedOf(duel.player()) <= kSpreadSpeedMin);
        zoomCalls += hasZoom(duel) ? 1 : 0;
    }
    CHECK(zoomCalls == 0);
}
