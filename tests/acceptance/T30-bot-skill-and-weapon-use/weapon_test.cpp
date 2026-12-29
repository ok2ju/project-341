#include "botskills.h"

#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/gunner.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/weapon.h"
#include "sim/world_state.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace botskills;

namespace {

constexpr int kDifficulty = decide::kDifficulty;

WeaponRow signatureOf(std::uint8_t character) { return loadout::rowOf(character, kSignatureSlot); }

// A distance on the field that is inside the range of the signature weapon, far from both limits.
float insideOf(const WeaponRow &row) {
    return row.botRangeMin > 0.0f ? row.botRangeMin + 150.0f : row.botRangeMax * 0.5f;
}

// A distance on the field that is outside the range.
float outsideOf(const WeaponRow &row) {
    return row.botRangeMin > 0.0f ? row.botRangeMin * 0.5f : row.botRangeMax + 200.0f;
}

void setSignatureAmmo(Duel &duel, int magazine, int reserve) {
    shots::editPlayer(duel.world, kBot, [=](PlayerState &player) {
        player.magazine[1] = magazine;
        player.reserve[1] = reserve;
    });
}

// A duel with the skills off. The bot holds the weapon of `hand`, both weapons are full, and the
// enemy is not in view yet.
Duel armedDuel(std::uint8_t character, std::uint8_t hand) {
    Duel duel(field(), armedConfig(character), kDifficulty);
    setUp(duel);
    loadout::takeInHand(duel.world, hand, kBot);
    return duel;
}

} // namespace

// Criterion A3, PLAN 9 "Weapon choice".
TEST_CASE("choice: the signature weapon inside its range and with ammunition") {
    struct Ammo {
        std::string name;
        int magazine, reserve;
        bool isUsable;
    };
    for (const std::uint8_t character : {loadout::bolt(), loadout::mast()}) {
        CAPTURE(characterTable()[character].codeName);
        const WeaponRow row = signatureOf(character);
        REQUIRE(row.botRangeMax > row.botRangeMin + 2.0f);
        struct Distance {
            std::string name;
            float units;
            bool isInside;
        };
        std::vector<Distance> distances{
            {"at botRangeMin", row.botRangeMin, true},
            {"between", (row.botRangeMin + row.botRangeMax) * 0.5f, true},
            {"at botRangeMax", row.botRangeMax, true},
            {"above botRangeMax", row.botRangeMax + 1.0f, false},
        };
        if (row.botRangeMin > 0.0f) {
            distances.push_back({"under botRangeMin", row.botRangeMin - 1.0f, false});
        }
        for (const Ammo &ammo :
             {Ammo{"full", row.magazine, row.reserve, true},
              Ammo{"an empty magazine with a reserve", 0, 1, true},
              Ammo{"the last shot", 1, 0, true}, Ammo{"no ammunition", 0, 0, false}}) {
            CAPTURE(ammo.name);
            for (const Distance &distance : distances) {
                CAPTURE(distance.name);
                // The weapon in hand and the ammunition of the base weapon do not count.
                for (const std::uint8_t hand : {kBaseSlot, kSignatureSlot}) {
                    PlayerState player;
                    player.active = true;
                    player.alive = true;
                    player.character = character;
                    player.weaponSlot = hand;
                    player.magazine = {hand == kBaseSlot ? shots::baseRow().magazine : 0,
                                       ammo.magazine};
                    player.reserve = {kInfiniteReserve, ammo.reserve};
                    const bool isSignature = ammo.isUsable && distance.isInside;
                    CHECK(int{chooseWeaponSlot(player, distance.units)} ==
                          int{isSignature ? kSignatureSlot : kBaseSlot});
                }
            }
        }
    }
    PlayerState nobody;
    nobody.magazine = {shots::baseRow().magazine, 0};
    for (const float units : {0.0f, 200.0f, 1000.0f}) {
        CAPTURE(units);
        CHECK(int{chooseWeaponSlot(nobody, units)} == int{kBaseSlot});
    }
}

// Criteria A3 and R9. The enemy stands still in view for the whole run. The bot asks for a weapon
// once, after its reaction and only when it holds the wrong one, and then keeps the right one.
TEST_CASE("choice: a bot in a duel switches once to the weapon of the distance (table)") {
    constexpr int kRunCalls = 4 * kTickRate;
    struct Row {
        std::string name;
        std::uint8_t hand;
        bool isInside;
        bool hasAmmo;
        std::uint8_t wanted;
    };
    for (const std::uint8_t character : {loadout::bolt(), loadout::mast()}) {
        CAPTURE(characterTable()[character].codeName);
        const WeaponRow signature = signatureOf(character);
        for (const Row &row :
             {Row{"inside from the base weapon", kBaseSlot, true, true, kSignatureSlot},
              Row{"inside from the signature weapon", kSignatureSlot, true, true, kSignatureSlot},
              Row{"outside from the signature weapon", kSignatureSlot, false, true, kBaseSlot},
              Row{"outside from the base weapon", kBaseSlot, false, true, kBaseSlot},
              Row{"no ammunition from the signature weapon", kSignatureSlot, true, false,
                  kBaseSlot},
              Row{"no ammunition from the base weapon", kBaseSlot, true, false, kBaseSlot}}) {
            CAPTURE(row.name);
            Duel duel = armedDuel(character, row.hand);
            if (!row.hasAmmo) {
                setSignatureAmmo(duel, 0, 0);
            }
            duel.show(kEnemy, ahead(row.isInside ? insideOf(signature) : outsideOf(signature)));
            const int reaction = difficultyRow(kDifficulty).reactionTicks;
            int requests = 0;
            int wrongRequests = 0; // for the weapon in hand, or while a switch runs
            int earlyRequests = 0;
            int buttonsInSwitch = 0;
            int shotsWithWanted = 0;
            for (int call = 0; call < kRunCalls; ++call) {
                play(duel);
                REQUIRE(duel.sees(kEnemy));
                const PlayerState &player = duel.player();
                const bool isSwitching = player.switchTimer > 0;
                const int asked = duel.cmd.weapon;
                requests += asked != 0 ? 1 : 0;
                wrongRequests +=
                    asked != 0 && (isSwitching || asked == int{player.weaponSlot}) ? 1 : 0;
                earlyRequests += asked != 0 && call < reaction ? 1 : 0;
                buttonsInSwitch +=
                    isSwitching && (duel.cmd.buttons & (kButtonFire | kButtonReload)) != 0 ? 1 : 0;
                shotsWithWanted +=
                    gunfight::hasFired(duel.world, kBot) && player.weaponSlot == row.wanted ? 1 : 0;
            }
            CHECK(int{duel.player().weaponSlot} == int{row.wanted});
            CHECK(requests == (row.hand == row.wanted ? 0 : 1));
            CHECK(wrongRequests == 0);
            CHECK(earlyRequests == 0);
            CHECK(buttonsInSwitch == 0);
            CHECK(shotsWithWanted > 0);
        }
    }
}

// Criterion R9: "`weapon` is 0 while a switch runs". The distance changes in the middle of the
// switch. A bot that turns the switch back starts a new one of kSwitchTicks.
TEST_CASE("choice: a bot does not turn a running switch back") {
    const WeaponRow signature = signatureOf(loadout::bolt());
    Duel duel = armedDuel(loadout::bolt(), kBaseSlot);
    duel.show(kEnemy, ahead(insideOf(signature)));
    for (int call = 0; call < 2 * kDecisionTicks + difficultyRow(kDifficulty).reactionTicks &&
                       duel.player().switchTimer == 0;
         ++call) {
        play(duel);
    }
    REQUIRE(duel.player().switchTimer > 0);
    REQUIRE(int{duel.player().pendingSlot} == int{kSignatureSlot});
    duel.show(kEnemy, ahead(outsideOf(signature)));
    int requests = 0;
    for (int call = 0; call < kSwitchTicks && duel.player().switchTimer > 0; ++call) {
        requests += duel.cmd.weapon != 0 ? 1 : 0;
        play(duel);
        REQUIRE(duel.sees(kEnemy));
    }
    CHECK(requests == 0);
    CHECK(int{duel.player().weaponSlot} == int{kSignatureSlot});
    // Then it asks for the base weapon.
    CHECK(int{duel.cmd.weapon} == int{kBaseSlot});
}

// Criterion R9, night choice 7. An enemy that is out of view is no target: the bot keeps the
// weapon in hand, also when it is the wrong one for the last distance or has no ammunition.
TEST_CASE("choice: a bot with no target keeps its weapon (table: 5 rows)") {
    struct Row {
        std::string name;
        std::uint8_t character;
        std::uint8_t hand;
        bool isRemembered;
        bool hasAmmo;
    };
    for (const Row &row :
         {Row{"the scatter gun and no enemy", loadout::bolt(), kSignatureSlot, false, true},
          Row{"the long rifle and no enemy", loadout::mast(), kSignatureSlot, false, true},
          Row{"the base weapon and no enemy", loadout::bolt(), kBaseSlot, false, true},
          Row{"an empty scatter gun and no enemy", loadout::bolt(), kSignatureSlot, false, false},
          Row{"the scatter gun and a far enemy in memory", loadout::bolt(), kSignatureSlot, true,
              true}}) {
        CAPTURE(row.name);
        Duel duel = armedDuel(row.character, row.hand);
        if (!row.hasAmmo) {
            setSignatureAmmo(duel, 0, 0);
        }
        if (row.isRemembered) {
            // In view for fewer calls than the reaction takes.
            duel.show(kEnemy, ahead(outsideOf(signatureOf(row.character))));
            duel.loopStill(difficultyRow(kDifficulty).reactionTicks / 2);
            duel.hide(kEnemy);
            duel.loopStill();
        }
        int requests = 0;
        for (int call = 0; call < 3 * kDecisionTicks; ++call) {
            duel.loopStill();
            REQUIRE(duel.gunner().target() == gunfight::kNoTarget);
            REQUIRE(duel.bot.beliefs().empty() == !row.isRemembered);
            requests += duel.cmd.weapon != 0 ? 1 : 0;
        }
        CHECK(requests == 0);
        CHECK(int{duel.player().weaponSlot} == int{row.hand});
    }
}

// Criterion R9: the magazine and the reserve of the weapon in hand decide the reload. The commands
// are dropped, so each call has the ammunition of its row. In each row the other weapon alone would
// give the other result, or its numbers do.
TEST_CASE("reload: the weapon in hand decides and not the other one (table: 11 rows)") {
    const WeaponRow base = shots::baseRow();
    const WeaponRow signature = signatureOf(loadout::bolt());
    const int half = (signature.magazine + 1) / 2; // the smallest count that is not under half
    REQUIRE(half > 1);
    REQUIRE(2 * half < base.magazine);
    struct Row {
        std::string name;
        std::uint8_t hand;
        int baseShots;
        int shots, reserve; // of the signature weapon
        bool hasEnemy;      // in view and inside the range of the signature weapon
        bool isReload;
    };
    const int full = signature.magazine;
    const int spare = signature.reserve;
    const std::vector<Row> rows{
        {"signature empty", kSignatureSlot, base.magazine, 0, spare, false, true},
        {"signature under half", kSignatureSlot, base.magazine, half - 1, spare, false, true},
        {"signature at half", kSignatureSlot, 0, half, spare, false, false},
        {"signature full and base empty", kSignatureSlot, 0, full, spare, false, false},
        {"signature empty with no reserve", kSignatureSlot, base.magazine, 0, 0, false, false},
        {"signature under half with no reserve", kSignatureSlot, 0, half - 1, 0, false, false},
        {"base full and signature empty", kBaseSlot, base.magazine, 0, spare, false, false},
        {"base under half and signature full", kBaseSlot, (base.magazine / 2) - 1, full, spare,
         false, true},
        {"base empty and signature empty", kBaseSlot, 0, 0, 0, false, true},
        {"signature empty with an enemy", kSignatureSlot, base.magazine, 0, spare, true, true},
        {"signature with one shot and an enemy", kSignatureSlot, 0, 1, spare, true, false},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        Duel duel = armedDuel(loadout::bolt(), row.hand);
        if (row.hasEnemy) {
            duel.show(kEnemy, ahead(insideOf(signature)));
            duel.loopStill(difficultyRow(kDifficulty).reactionTicks + 1);
            REQUIRE(duel.gunner().target() == kEnemy);
        }
        loadout::setCounts(duel.world, {{row.baseShots, base.reserve}, {row.shots, row.reserve}},
                           kBot);
        int wrongKeys = 0;
        for (int call = 0; call < kDecisionTicks; ++call) {
            duel.loopStill();
            wrongKeys += gunfight::holds(duel.cmd, kButtonReload) != row.isReload ? 1 : 0;
        }
        CHECK(wrongKeys == 0);
    }
}

// Criteria R9 and night choice 8. The scatter gun comes into the hand empty, with a reserve. The
// bot reloads it after the switch, and not in the switch, and shoots it.
TEST_CASE("reload: a bot fills its empty signature weapon after the switch") {
    const WeaponRow signature = signatureOf(loadout::bolt());
    Duel duel = armedDuel(loadout::bolt(), kBaseSlot);
    setSignatureAmmo(duel, 0, signature.reserve);
    duel.show(kEnemy, ahead(insideOf(signature)));
    const int calls = difficultyRow(kDifficulty).reactionTicks + kSwitchTicks +
                      signature.reloadTicks + (2 * kTickRate);
    int keysInSwitch = 0;
    int keyCalls = 0;
    int signatureShots = 0;
    for (int call = 0; call < calls; ++call) {
        play(duel);
        const bool hasKey = gunfight::holds(duel.cmd, kButtonReload);
        keyCalls += hasKey ? 1 : 0;
        keysInSwitch += hasKey && duel.player().switchTimer > 0 ? 1 : 0;
        signatureShots +=
            gunfight::hasFired(duel.world, kBot) && duel.player().weaponSlot == kSignatureSlot ? 1
                                                                                               : 0;
    }
    CHECK(keyCalls == 1);
    CHECK(keysInSwitch == 0);
    CHECK(signatureShots > 0);
    CHECK(duel.player().reserve[1] == signature.reserve - signature.magazine);
}

// Criterion R11: the row of the weapon in use decides the stop rule. The scatter gun has less
// spread in motion than kStopSpreadMove, and the long rifle and the base weapon have more.
TEST_CASE("stop: the scatter gun fires in a strafe and the long rifle at rest") {
    constexpr int kRunCalls = 6 * kTickRate;
    for (const std::uint8_t character : {loadout::bolt(), loadout::mast()}) {
        CAPTURE(characterTable()[character].codeName);
        const WeaponRow row = signatureOf(character);
        const bool mustStop = row.spreadMove > kStopSpreadMove;
        REQUIRE(mustStop == (character == loadout::mast()));
        Duel duel = armedDuel(character, kSignatureSlot);
        duel.show(kEnemy, ahead(insideOf(row)));
        // The bot runs when it meets the enemy.
        shots::editPlayer(duel.world, kBot, [](PlayerState &player) {
            player.velocity = {0.0f, MoveTuning{}.maxSpeed, 0.0f};
        });
        int shotCount = 0;
        int fastShots = 0;
        int strafeCalls = 0;
        int movesWithTarget = 0;
        for (int call = 0; call < kRunCalls; ++call) {
            play(duel);
            REQUIRE(duel.sees(kEnemy));
            const bool isReloading = duel.player().reloadTimer > 0;
            if (gunfight::hasFired(duel.world, kBot)) {
                ++shotCount;
                fastShots += gunfight::speedOf(duel.player()) > kSpreadSpeedMin ? 1 : 0;
            }
            strafeCalls += gunfight::isStrafe(duel.cmd) ? 1 : 0;
            movesWithTarget += duel.gunner().target() == kEnemy && !isReloading &&
                                       !gunfight::holds(duel.cmd, kButtonReload) &&
                                       follow::moves(duel.cmd)
                                   ? 1
                                   : 0;
        }
        CHECK(shotCount >= 2);
        if (mustStop) {
            CHECK(fastShots == 0);
            CHECK(movesWithTarget == 0);
        } else {
            CHECK(fastShots > 0);
            CHECK(strafeCalls > kTickRate);
        }
    }
}

// "The weapon in use is the one in hand, or during a switch the new one. Its row decides the stop
// rule" (plan.md). So a bot strafes on its way to the scatter gun and stands on its way back.
TEST_CASE("stop: in a switch the new weapon decides (table: 2 rows)") {
    const WeaponRow signature = signatureOf(loadout::bolt());
    REQUIRE(signature.spreadMove <= kStopSpreadMove);
    REQUIRE(shots::baseRow().spreadMove > kStopSpreadMove);
    for (const bool isToSignature : {true, false}) {
        CAPTURE(isToSignature);
        const std::uint8_t wanted = isToSignature ? kSignatureSlot : kBaseSlot;
        Duel duel = armedDuel(loadout::bolt(), loadout::otherSlot(wanted));
        // Seen right before a decision, so the goal is Fight when the reaction ends.
        loopToBeforeDecision(duel, 2);
        duel.show(kEnemy, ahead(isToSignature ? insideOf(signature) : outsideOf(signature)));
        int switchCalls = 0;
        int strafeCalls = 0;
        for (int call = 0; call < difficultyRow(kDifficulty).reactionTicks + kSwitchTicks; ++call) {
            play(duel);
            if (duel.player().switchTimer > 0) {
                REQUIRE(int{duel.player().pendingSlot} == int{wanted});
                REQUIRE(duel.bot.goal().kind == GoalKind::Fight);
                ++switchCalls;
                strafeCalls += gunfight::isStrafe(duel.cmd) ? 1 : 0;
            }
        }
        REQUIRE(switchCalls > 1);
        CHECK(strafeCalls == (isToSignature ? switchCalls : 0));
    }
}
