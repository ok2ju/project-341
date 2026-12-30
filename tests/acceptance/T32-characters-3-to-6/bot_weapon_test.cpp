#include "roster.h"

#include "bots/bot.h"
#include "bots/gunner.h"

#include "acceptance/T21-decisions-and-round-plan/decide.h"
#include "acceptance/T22-aiming-and-gunplay/gunfight.h"
#include "acceptance/T30-bot-skill-and-weapon-use/botskills.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace roster;
using gunfight::Duel;

// How a bot uses the four signature weapons, and that a hurt bot goes to the three characters that
// can protect it.

namespace {

constexpr int kDifficulty = decide::kDifficulty;

// A bot with the skills off, the weapon of `gun` in hand and nobody in view.
Duel duelWith(const gunfight::Place &place, const Gun &gun, int difficulty = kDifficulty) {
    Duel duel(place, botskills::armedConfig(gun.character), difficulty);
    botskills::setUp(duel);
    loadout::takeInHand(duel.world, kSignatureSlot, kUser);
    return duel;
}

// A distance on the field inside the range of the weapon, far from both limits.
float insideOf(const WeaponRow &row) {
    return row.botRangeMin > 0.0f ? row.botRangeMin + 150.0f : row.botRangeMax * 0.5f;
}

// One loop with the command of the bot and full ammunition.
void playArmed(Duel &duel) {
    loadout::setCounts(duel.world, loadout::fullCounts(duel.player().character), kUser);
    botskills::play(duel);
}

// The enemy at rest `distance` units east of the bot, wherever its strafe took it.
void keepAhead(Duel &duel, float distance) {
    duel.show(kEnemy, duel.player().origin + glm::vec3(distance, 0.0f, 0.0f));
}

// The open field of T30 with a low wall `ahead` units east of the bot.
gunfight::Place lowWallField(float ahead, float height) {
    const float x = botskills::ahead(ahead).x;
    std::string entities;
    for (int index = 0; index < botskills::kTeamSize; ++index) {
        entities += movement::spawn(decide::spawnSpot(0, index), decide::kEast, 0) +
                    movement::spawn(decide::spawnSpot(1, index), decide::kWest, 1);
    }
    const auto screen = [](float at) {
        return movement::box({at - 8.0f, -208.0f, 0.0f}, {at + 8.0f, 208.0f, 256.0f}, "wall");
    };
    return gunfight::Place(
        nav::roomMap(decide::kFieldMins, decide::kFieldMaxs,
                     screen(-decide::kScreenX) + screen(decide::kScreenX) +
                         movement::box({x, -200.0f, 0.0f}, {x + 8.0f, 200.0f, height}, "wall"),
                     entities));
}

} // namespace

// Criterion R29.
TEST_CASE("choice: the signature weapon of each new character inside its range (table)") {
    for (const Gun &gun : {rail(), launcher(), lobber(), lance()}) {
        CAPTURE(gun.name);
        const WeaponRow row = gun.row();
        PlayerState player;
        player.active = true;
        player.alive = true;
        player.character = gun.character;
        player.magazine = {shots::baseRow().magazine, row.magazine};
        player.reserve = {kInfiniteReserve, row.reserve};
        const auto slotAt = [&player](float distance) {
            return int{chooseWeaponSlot(player, distance)};
        };
        CHECK(slotAt(row.botRangeMin) == int{kSignatureSlot});
        CHECK(slotAt((row.botRangeMin + row.botRangeMax) * 0.5f) == int{kSignatureSlot});
        CHECK(slotAt(row.botRangeMax) == int{kSignatureSlot});
        CHECK(slotAt(row.botRangeMax + 1.0f) == int{kBaseSlot});
        if (row.botRangeMin > 0.0f) {
            CHECK(slotAt(row.botRangeMin - 1.0f) == int{kBaseSlot});
        }
    }
}

// Criterion R29, and the worry "a bot blows itself up": the aiming stage alone with the row of the
// weapon, because a bot takes its base weapon for a near enemy.
TEST_CASE("own splash: no fire at an enemy so near that the splash reaches the bot (table)") {
    constexpr float kHalfBox = 16.0f;
    for (const Gun &gun : splashGuns()) {
        CAPTURE(gun.name);
        const WeaponRow row = gun.row();
        for (const float beyond : {-2.0f, 2.0f}) {
            CAPTURE(beyond);
            gunfight::Rig rig(1);
            rig.row = row;
            rig.seen = {kEnemy};
            rig.level = difficultyRow(kMaxDifficulty);
            rig.level.aimError = 0.0f;
            // The aim is on the floor under the enemy, and the box of the bot begins there too.
            const float distance = row.splashRadius + kHalfBox + beyond;
            senses::placeLooking(rig.world, kEnemy,
                                 gunfight::kBotSpot + glm::vec3(distance, 0.0f, 0.0f),
                                 decide::kWest);
            int fires = 0;
            for (int call = 0; call < kTickRate; ++call) {
                gunfight::healOthers(rig.world, kUser);
                p341::UserCmd turn = senses::holdStill(rig.world, kUser);
                turn.yaw = rig.cmd.yaw;
                turn.pitch = rig.cmd.pitch;
                rig.loopWith(turn, kEnemy);
                fires += gunfight::holds(rig.cmd, kButtonFire) ? 1 : 0;
            }
            CHECK(rig.gunner.target() == kEnemy);
            CHECK((fires > 0) == (beyond > 0.0f));
        }
    }
}

// Criterion R29, and the worry "a bot blows itself up". The bot sees the enemy over a low wall, and
// the way to its feet ends on the wall. The far wall is out of reach of the splash.
TEST_CASE("own splash: a bot does not fire the launcher into a near wall (table: 3 fields)") {
    struct Row {
        std::string name;
        float wall; // its distance from the bot, 0 = none
        float height;
        bool isFiring;
    };
    constexpr float kEnemyDistance = 500.0f;
    const Gun gun = launcher();
    for (const Row &row : {Row{"no wall", 0.0f, 0.0f, true}, Row{"near", 100.0f, 42.0f, false},
                           Row{"far", 300.0f, 27.0f, true}}) {
        CAPTURE(row.name);
        const gunfight::Place place =
            lowWallField(row.wall > 0.0f ? row.wall : 900.0f, row.wall > 0.0f ? row.height : 1.0f);
        Duel duel = duelWith(place, gun);
        const glm::vec3 enemy = botskills::ahead(kEnemyDistance);
        duel.show(kEnemy, enemy);
        const glm::vec3 feet = enemy + glm::vec3(0.0f, 0.0f, kPlayerMins.z + 0.1f);
        REQUIRE(senses::hasClearRay(duel.world, kUser, kEnemy));
        REQUIRE(senses::hasClearRay(duel.world, kUser, feet) == (row.wall == 0.0f));
        // The bot stays: only its view follows its command.
        int fires = 0;
        for (int call = 0; call < 3 * kTickRate; ++call) {
            duel.loopTurning(1);
            REQUIRE(duel.sees(kEnemy));
            fires += gunfight::holds(duel.cmd, kButtonFire) ? 1 : 0;
        }
        CHECK(duel.gunner().target() == kEnemy);
        CHECK((fires > 0) == row.isFiring);
    }
}

// Criterion R29. The enemy is inside the range, and its lead is far beyond the reach of the lobber.
TEST_CASE("no angle: a bot does not fire the lobber at an enemy that it cannot reach") {
    for (const float speed : {0.0f, 3000.0f}) {
        CAPTURE(speed);
        Duel duel = duelWith(botskills::field(), lobber());
        const float distance = insideOf(lobber().row());
        int fires = 0;
        for (int call = 0; call < 3 * kTickRate; ++call) {
            duel.show(kEnemy, botskills::ahead(distance));
            shots::editPlayer(duel.world, kEnemy, [speed](PlayerState &player) {
                player.velocity = glm::vec3(speed, 0.0f, 0.0f);
            });
            duel.loopTurning(1);
            REQUIRE(duel.sees(kEnemy));
            fires += gunfight::holds(duel.cmd, kButtonFire) ? 1 : 0;
        }
        CHECK(duel.gunner().target() == kEnemy);
        CHECK((fires > 0) == (speed == 0.0f));
    }
}

// Criterion R29: the rail has more spread in motion than kStopSpreadMove.
TEST_CASE("stop: a bot shoots the rail at rest and the other three in a strafe (table)") {
    for (const Gun &gun : {rail(), launcher(), lobber(), lance()}) {
        CAPTURE(gun.name);
        const WeaponRow row = gun.row();
        const bool mustStop = row.spreadMove > kStopSpreadMove;
        REQUIRE(mustStop == (gun.name == "rail"));
        Duel duel = duelWith(botskills::field(), gun);
        keepAhead(duel, insideOf(row));
        shots::editPlayer(duel.world, kUser, [](PlayerState &player) {
            player.velocity = {0.0f, MoveTuning{}.maxSpeed, 0.0f};
        });
        int shotCount = 0;
        int fastShots = 0;
        for (int call = 0; call < 6 * kTickRate; ++call) {
            keepAhead(duel, insideOf(row));
            playArmed(duel);
            REQUIRE(duel.sees(kEnemy));
            if (gunfight::hasFired(duel.world, kUser)) {
                CHECK(int{duel.player().weaponSlot} == int{kSignatureSlot});
                ++shotCount;
                fastShots += gunfight::speedOf(duel.player()) > kSpreadSpeedMin ? 1 : 0;
            }
        }
        CHECK(shotCount >= 2);
        CHECK((fastShots > 0) == !mustStop);
        CHECK(duel.player().health == kFullHealth); // nobody hurt itself
    }
}

// Criterion R29: a burst counts the WeaponFire events, and one of them is 12 ticks of beam.
TEST_CASE("burst: a burst of the lance ends after its count of WeaponFire events") {
    const Gun gun = lance();
    Duel duel = duelWith(botskills::field(), gun, kMaxDifficulty);
    const int burstShots = difficultyRow(kMaxDifficulty).burstShots;
    std::vector<std::uint64_t> ticks;
    int impacts = 0;
    for (int call = 0; call < 8 * kTickRate; ++call) {
        keepAhead(duel, insideOf(gun.row()));
        playArmed(duel);
        impacts += eventCount(duel.world, EventType::Impact, kUser);
        if (gunfight::hasFired(duel.world, kUser)) {
            ticks.push_back(duel.world.state().tick);
        }
    }
    const auto bursts = gunfight::burstsOf(ticks, kBurstPauseTicks - 1);
    REQUIRE(bursts.size() >= 4U);
    std::size_t longest = 0;
    std::size_t whole = 0;
    for (std::size_t i = 0; i + 1 < bursts.size(); ++i) {
        longest = std::max(longest, bursts[i].size());
        whole += bursts[i].size() == static_cast<std::size_t>(burstShots) ? 1U : 0U;
    }
    CHECK(longest == static_cast<std::size_t>(burstShots));
    CHECK(whole * 2 > bursts.size());
    CHECK(impacts > 4 * static_cast<int>(ticks.size())); // a beam and not single shots
}

// Criterion R26 (decision 536): Brace works on Kite only.
TEST_CASE("retreat: a hurt bot goes to Wren and Flint and Moss and not to Kite (table)") {
    for (const std::string_view name : {"Kite", "Wren", "Flint", "Moss"}) {
        CAPTURE(name);
        MatchConfig config = botskills::armedConfig(loadout::bolt());
        config.characters[kTeammate] = loadout::idOf(name);
        config.characters[kSecondTeammate] = loadout::bolt();
        decide::Stage stage({.spawns = botskills::kTeamSize}, config);
        senses::placeLooking(stage.world, kUser, botskills::botSpot(), decide::kEast);
        placeOnGround(stage.world, kTeammate,
                      botskills::botSpot() + glm::vec3(-64.0f, 128.0f, 0.0f));
        signature::setHealth(stage.world, kUser, kRetreatHealth - 1);
        decide::loopToFirstDecision(stage, kUser);
        const BotGoal goal = stage.squad.bot(kUser).goal();
        const bool canProtect = name != "Kite";
        CHECK(goal.kind == (canProtect ? GoalKind::Retreat : GoalKind::Hold));
        CHECK(goal.slot == (canProtect ? kTeammate : -1));
    }
}
