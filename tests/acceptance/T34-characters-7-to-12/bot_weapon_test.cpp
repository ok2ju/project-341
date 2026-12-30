#include "newcomers.h"

#include "bots/bot.h"
#include "bots/gunner.h"

#include "acceptance/T21-decisions-and-round-plan/decide.h"
#include "acceptance/T22-aiming-and-gunplay/gunfight.h"
#include "acceptance/T30-bot-skill-and-weapon-use/botskills.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;
using namespace players;
using namespace newcomers;
using gunfight::Duel;
using gunfight::holds;

// How a bot uses the six signature weapons, and to whom a hurt bot goes.

namespace {

constexpr int kDifficulty = decide::kDifficulty;

// A bot with the skills off, the weapon of `gun` in hand and nobody in view.
Duel duelWith(const Gun &gun, int difficulty = kDifficulty) {
    Duel duel(botskills::field(), botskills::armedConfig(gun.character), difficulty);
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

bool isAtRest(const UserCmd &cmd) { return cmd.forward == 0.0f && cmd.right == 0.0f; }

} // namespace

// Criterion R28.
TEST_CASE("choice: the signature weapon of each new character inside its range (table)") {
    for (const Gun &gun : allGuns()) {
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

// Criterion R28 (change 3 of the design). The rows with a changed interval show both sides of each
// whole factor. The intervals are parts of the one of the base weapon, so the tuning of T35 does
// not break the case.
TEST_CASE("burst: only a fast weapon that is not a beam gets a longer one (table: each weapon at "
          "each difficulty)") {
    const int baseInterval = shots::baseRow().fireInterval;
    REQUIRE(baseInterval % 3 == 0);
    REQUIRE(baseInterval % 2 == 0);
    REQUIRE(baseInterval / stinger().row().fireInterval > 1); // the stinger is a fast one
    for (int difficulty = kMinDifficulty; difficulty <= kMaxDifficulty; ++difficulty) {
        const DifficultyRow &level = difficultyRow(difficulty);
        CAPTURE(difficulty);
        for (std::size_t id = 0; id < weaponTable().size(); ++id) {
            CAPTURE(id);
            const WeaponRow &row = weaponTable()[id];
            const bool isStinger = id == std::size_t{stinger().id()};
            CHECK(burstShots(row, level) ==
                  level.burstShots * (isStinger ? baseInterval / row.fireInterval : 1));
        }
        for (const auto &[interval, factor] :
             {std::pair{baseInterval + 1, 1}, std::pair{baseInterval, 1},
              std::pair{baseInterval / 2 + 1, 1}, std::pair{baseInterval / 2, 2},
              std::pair{baseInterval / 3 + 1, 2}, std::pair{baseInterval / 3, 3},
              std::pair{1, baseInterval}}) {
            CAPTURE(interval);
            WeaponRow row = stinger().row();
            row.fireInterval = interval;
            CHECK(burstShots(row, level) == level.burstShots * factor);
        }
    }
    CHECK(burstShots(roster::lance().row(), difficultyRow(kDifficulty)) ==
          difficultyRow(kDifficulty).burstShots);
}

// Criterion R28, and the worry "a bot with the stinger fires only a tiny burst".
TEST_CASE("burst: a bot with the stinger fires its whole number of shots and then stops") {
    const Gun gun = stinger();
    Duel duel = duelWith(gun, kMaxDifficulty);
    const auto wanted =
        static_cast<std::size_t>(burstShots(gun.row(), difficultyRow(kMaxDifficulty)));
    REQUIRE(wanted > static_cast<std::size_t>(difficultyRow(kMaxDifficulty).burstShots));
    std::vector<std::uint64_t> ticks;
    for (int call = 0; call < 8 * kTickRate; ++call) {
        keepAhead(duel, insideOf(gun.row()));
        playArmed(duel);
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
        whole += bursts[i].size() == wanted ? 1U : 0U;
    }
    CHECK(longest == wanted);
    CHECK(whole * 2 > bursts.size());
}

// Criterion R28.
TEST_CASE("aim: the dart gun aims at the middle of the body or of the head with a lead (table)") {
    const WeaponRow row = dartGun().row();
    PlayerState player;
    player.origin = {0.0f, 0.0f, 24.0f};
    for (const bool isHead : {false, true}) {
        for (const float speed : {0.0f, 320.0f}) {
            CAPTURE(isHead);
            CAPTURE(speed);
            Belief target{};
            target.slot = kEnemy;
            target.source = BeliefSource::Seen;
            target.position = {600.0f, 0.0f, 24.0f};
            target.velocity = {0.0f, speed, 0.0f};
            const std::optional<ProjectileAim> aim = projectileAim(player, row, target, isHead);
            REQUIRE(aim.has_value());
            const glm::vec3 middle =
                target.position + shots::aimPoint(isHead ? HitZone::Head : HitZone::Body, false);
            const float flight = glm::distance(shots::eyeOf(player), middle) / row.projectileSpeed;
            CAPTURE(movement::vec(aim->point));
            // The second step of the lead adds less than a unit to the first.
            CHECK(isNearVector(aim->point, middle + target.velocity * flight, 1.0f));
        }
    }
}

// Criterion R28: the aiming stage alone with the row of the thumper, because a bot takes its base
// weapon for a near enemy.
TEST_CASE("own splash: no thumper shot at an enemy so near that the splash reaches the bot") {
    constexpr float kHalfBox = 16.0f;
    const WeaponRow row = thumper().row();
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
                             gunfight::kBotSpot + glm::vec3(distance, 0.0f, 0.0f), decide::kWest);
        int fires = 0;
        for (int call = 0; call < kTickRate; ++call) {
            gunfight::healOthers(rig.world, kUser);
            UserCmd turn = senses::holdStill(rig.world, kUser);
            turn.yaw = rig.cmd.yaw;
            turn.pitch = rig.cmd.pitch;
            rig.loopWith(turn, kEnemy);
            fires += holds(rig.cmd, kButtonFire) ? 1 : 0;
        }
        CHECK(rig.gunner.target() == kEnemy);
        CHECK((fires > 0) == (beyond > 0.0f));
    }
}

// Criterion R28.
TEST_CASE("stop: a bot shoots the coil gun and the hand cannon at rest and the other four in a "
          "strafe (table)") {
    for (const Gun &gun : allGuns()) {
        CAPTURE(gun.name);
        const WeaponRow row = gun.row();
        const bool mustStop = gun.name == "coil gun" || gun.name == "hand cannon";
        REQUIRE((row.spreadMove > kStopSpreadMove) == mustStop);
        Duel duel = duelWith(gun);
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

// Criterion R29, one command at a time: the aiming stage of a bot with the coil gun and no aim
// error. The bot holds fire in each tick before.
TEST_CASE("charge of a bot: when it holds fire and when it releases (table: 11 rows)") {
    struct Row {
        std::string name;
        bool isFull;
        bool hasTarget;
        float yawOff; // of the view from the enemy, degrees
        float speed;  // of the bot
        std::int32_t magazine;
        float distance;
        bool isFireHeld;
    };
    const WeaponRow gun = coilGun().row();
    const float far = insideOf(gun);
    const float near = gun.botRangeMin - 200.0f; // the base weapon is right
    const std::int32_t full = gun.magazine;
    const float fast = MoveTuning{}.maxSpeed;
    const std::vector<Row> rows = {
        {"small and aimed", false, true, 0.0f, 0.0f, full, far, true},
        {"small and not aimed", false, true, 90.0f, 0.0f, full, far, true},
        {"small and too fast", false, true, 0.0f, fast, full, far, true},
        {"small with no target", false, false, 0.0f, 0.0f, full, far, false},
        {"full and aimed", true, true, 0.0f, 0.0f, full, far, false},
        {"full and not aimed", true, true, 90.0f, 0.0f, full, far, true},
        {"full and too fast", true, true, 0.0f, fast, full, far, true},
        {"full with no target", true, false, 0.0f, 0.0f, full, far, true},
        {"full with no target on the way", true, false, 0.0f, fast, full, far, true},
        {"full and a switch", true, true, 90.0f, 0.0f, full, near, false},
        {"full with no target and a reload", true, false, 0.0f, 0.0f, 1, far, false},
    };
    REQUIRE(2 < full); // one shot is under the half, so a bot with no enemy reloads
    for (const Row &row : rows) {
        CAPTURE(row.name);
        gunfight::Rig rig(1);
        rig.row = gun;
        rig.level = difficultyRow(kMaxDifficulty);
        rig.level.aimError = 0.0f;
        const glm::vec3 spot = botskills::botSpot();
        senses::placeLooking(rig.world, kUser, spot, decide::kEast);
        senses::placeLooking(rig.world, kEnemy, spot + glm::vec3(row.distance, 0.0f, 0.0f),
                             decide::kWest);
        shots::editPlayer(rig.world, kUser,
                          [](PlayerState &player) { player.character = coilGun().character; });
        loadout::takeInHand(rig.world, kSignatureSlot, kUser);
        if (row.hasTarget) {
            rig.seen = {kEnemy};
        }
        rig.loopStill(gunfight::kNoFight, rig.level.reactionTicks + 1);
        REQUIRE(rig.gunner.target() == (row.hasTarget ? kEnemy : gunfight::kNoTarget));

        const auto counts = loadout::fullCounts(coilGun().character);
        loadout::setCounts(rig.world, {counts.base, {row.magazine, counts.signature.res}});
        setCharge(rig.world, row.isFull ? gun.chargeTicks : gun.chargeTicks / 2);
        shots::editPlayer(rig.world, kUser, [&row](PlayerState &player) {
            player.velocity = {0.0f, row.speed, 0.0f};
        });
        UserCmd hold = shots::fireAlong(decide::kEast + row.yawOff);
        rig.loopWith(hold, gunfight::kNoFight);
        REQUIRE((chargeOf(rig.world) == gun.chargeTicks) == row.isFull);
        CHECK(holds(rig.cmd, kButtonFire) == row.isFireHeld);
        CHECK(holds(rig.cmd, kButtonReload) == (row.magazine < full));
        CHECK((rig.cmd.weapon != 0) == (row.distance == near && row.hasTarget));
    }
}

// Criterion R29, and the worry "a bot never releases or wastes its charge".
TEST_CASE("charge of a bot: it shoots with a full charge only and hits an enemy at rest") {
    const Gun gun = coilGun();
    const WeaponRow row = gun.row();
    Duel duel = duelWith(gun, kMaxDifficulty);
    int shotCount = 0;
    int hits = 0;
    int lostCharges = 0;
    const int seconds = 10;
    for (int call = 0; call < seconds * kTickRate; ++call) {
        keepAhead(duel, insideOf(row));
        const std::int32_t before = duel.player().chargeTimer;
        const bool isRelease = !holds(duel.cmd, kButtonFire);
        playArmed(duel);
        if (gunfight::hasFired(duel.world, kUser)) {
            ++shotCount;
            CHECK(before == row.chargeTicks);
            CHECK(isRelease);
            CHECK(gunfight::speedOf(duel.player()) <= kSpreadSpeedMin);
            hits += static_cast<int>(shots::eventsOf(duel.world, EventType::Damage).size());
        } else {
            lostCharges += before > 0 && duel.player().chargeTimer == 0 ? 1 : 0;
        }
    }
    CAPTURE(shotCount);
    // Each shot takes `fireInterval` + `chargeTicks`. The bot gets at least half of them.
    CHECK(shotCount * 2 * (row.fireInterval + row.chargeTicks) >= seconds * kTickRate);
    CHECK(hits >= 2);
    CHECK(lostCharges == 0);
}

// Criterion R29. The enemy goes behind its screen.
TEST_CASE("charge of a bot: a small one ends with the target and a full one waits for the next "
          "target (table)") {
    const Gun gun = coilGun();
    const std::int32_t full = gun.row().chargeTicks;
    for (const bool isFull : {false, true}) {
        CAPTURE(isFull);
        Duel duel = duelWith(gun, kMaxDifficulty);
        keepAhead(duel, insideOf(gun.row()));
        // The view stays 35 degrees off, so the bot cannot shoot before the enemy hides.
        const std::int32_t wanted = isFull ? full : full / 2;
        for (int call = 0; call < 3 * kTickRate && duel.player().chargeTimer < wanted; ++call) {
            duel.putBot(botskills::botSpot(), {.yaw = 35.0f, .pitch = 0.0f});
            UserCmd hold = senses::holdStill(duel.world, kUser);
            hold.buttons = duel.gunner().target() == kEnemy ? kButtonFire : std::uint16_t{0};
            duel.loopWith(duel.cmdsWith(hold));
        }
        REQUIRE(duel.player().chargeTimer == wanted);
        REQUIRE(duel.gunner().target() == kEnemy);
        REQUIRE(holds(duel.cmd, kButtonFire)); // also with the view off the enemy
        duel.hide(kEnemy);
        int fires = 0;
        int moves = 0;
        for (int call = 0; call < 2 * kTickRate; ++call) {
            botskills::play(duel);
            fires += gunfight::hasFired(duel.world, kUser) ? 1 : 0;
            moves += isAtRest(duel.cmd) ? 0 : 1;
            if (call > 1) {
                CHECK(duel.player().chargeTimer == (isFull ? full : 0));
            }
        }
        CHECK(fires == 0); // no shot into the air
        CHECK(loadout::countsOf(duel.world).signature.mag == gun.row().magazine);
        // The next target, for a bot that is back on its spot. A full charge needs no new one.
        CHECK(moves > kTickRate); // it waited on its way
        senses::placeLooking(duel.world, kUser, botskills::botSpot(), decide::kEast);
        int calls = 0;
        const int limit = 3 * kTickRate;
        while (calls < limit && !gunfight::hasFired(duel.world, kUser)) {
            keepAhead(duel, insideOf(gun.row()));
            botskills::play(duel);
            ++calls;
        }
        CAPTURE(calls);
        CHECK(calls < (isFull ? full : limit));
    }
}

// Criterion R28 (decision 536): Patch works on Pike only.
TEST_CASE("retreat: a hurt bot goes to each new character but Pike (table)") {
    for (const std::string_view name : kNames) {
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
        const bool canProtect = name != "Pike";
        CHECK(goal.kind == (canProtect ? GoalKind::Retreat : GoalKind::Hold));
        CHECK(goal.slot == (canProtect ? kTeammate : -1));
    }
}
