#include "newcomers.h"

#include "bots/bot.h"

#include "acceptance/T18-navigation/nav.h"
#include "acceptance/T21-decisions-and-round-plan/decide.h"
#include "acceptance/T22-aiming-and-gunplay/gunfight.h"
#include "acceptance/T30-bot-skill-and-weapon-use/botskills.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using namespace p341;
using namespace players;
using namespace newcomers;
using botskills::ahead;
using botskills::kSureLevel;
using botskills::spot;
using gunfight::Duel;

// Criterion R27: a whole bot presses each of the eighteen skills on the right player or place, and
// it does not press when the trigger is false. The rules of the triggers stand in trigger_test.cpp.

namespace {

constexpr float kFewestShare = 0.8f; // of the speed of a row: friction and gravity take a part

// Every call up to here can hold the press of a skill whose trigger is true (T30).
int mostCalls() {
    return difficultyRow(kSureLevel).reactionTicks + kDecisionTicks + kSkillAimTicks + 1;
}

// Plays until the command of the bot holds the button of `skill`. False: it never did. With
// `isMateShot` slot 5 shoots at slot 1, so that the teammate fights.
bool playToPress(Duel &duel, const Skill &skill, int calls, bool isMateShot = false) {
    for (int call = 0; call < calls; ++call) {
        Commands cmds = duel.cmdsWith(duel.cmd);
        if (isMateShot) {
            const Commands shot = senses::hitCmds(duel.world, kEnemy, kTeammate);
            senses::cmdOf(cmds, kEnemy) = shot[static_cast<std::size_t>(kEnemy)];
        }
        duel.loopWith(cmds);
        if (botskills::presses(duel, skill)) {
            return true;
        }
    }
    return false;
}

// The next tick runs the command with the press, and the skill is used.
GameEvent use(Duel &duel, const Skill &skill) {
    botskills::play(duel);
    REQUIRE(skills::uses(duel.world) == skills::useOf(skill, kUser));
    CHECK_FALSE(botskills::presses(duel, skill)); // one press, one call
    return shots::theEvent(duel.world, EventType::SkillUse);
}

// The bot on `place` with the view to the east, and only `skill` is ready.
Duel duelOf(const Skill &skill, glm::vec3 place = botskills::botSpot()) {
    Duel duel(botskills::field(), botskills::skillConfig(skill.character), kSureLevel);
    botskills::setUp(duel);
    duel.putBot(place, {.yaw = decide::kEast, .pitch = 0.0f});
    botskills::keepOnly(duel, skill);
    return duel;
}

glm::vec3 originOf(const Duel &duel, int slot) { return playerOf(duel.world, slot).origin; }

float distanceToEnemy(const Duel &duel) {
    return senses::distanceBetween(duel.world, kUser, kEnemy);
}

// What the use gave the velocity of `slot` along `way`.
float gainAlong(const Duel &duel, int slot, glm::vec3 before, glm::vec3 way) {
    return glm::dot(playerOf(duel.world, slot).velocity - before, glm::normalize(way));
}

float underThreshold(const Skill &skill) { return skill.row().t1 - 1.0f; }

// One room of 2080 units with two players per team. The bot goes from the west to the zone in the
// east. The enemies wait in a closed part behind the zone.
const gunfight::Place &longWay() {
    static const gunfight::Place kPlace(
        nav::roomMap(decide::kFieldMins, decide::kFieldMaxs,
                     movement::box({940.0f, -272.0f, 0.0f}, {956.0f, 272.0f, 256.0f}, "wall"),
                     movement::spawn({-960.0f, 0.0f, 24.0f}, decide::kEast, 0) +
                         movement::spawn({-960.0f, 128.0f, 24.0f}, decide::kEast, 0) +
                         movement::spawn({1000.0f, 0.0f, 24.0f}, decide::kWest, 1) +
                         movement::spawn({1000.0f, 128.0f, 24.0f}, decide::kWest, 1) +
                         movement::entity("zone", "",
                                          movement::box({700.0f, -80.0f, 0.0f},
                                                        {860.0f, 80.0f, 128.0f}, "zone"))));
    return kPlace;
}

Duel travelOf(const Skill &skill) {
    MatchConfig config = decide::zoneConfig(2, decide::kUnlockSoon);
    config.characters[kUser] = skill.character;
    config.skillsOn = true;
    Duel duel(longWay(), config, kSureLevel);
    botskills::keepOnly(duel, skill);
    return duel;
}

} // namespace

// Criterion R27, and the worry "a bot turns away and never uses Blink or Cord". The enemy is 400
// units in the east, and the way to the west is free.
TEST_CASE(
    "press: a hurt bot turns its back to the enemy and gets away with Blink and Cord (table: 2 "
    "skills)") {
    botskills::requireSureLevel();
    for (const Skill &skill : {blink(), cord()}) {
        CAPTURE(skill.name);
        const auto stage = [&skill](float health) {
            Duel duel = duelOf(skill, spot(0.0f));
            placeOnGround(duel.world, kTeammate, spot(-450.0f, 100.0f)); // for Cord
            botskills::setHealth(duel.world, kUser, health);
            duel.show(kEnemy, spot(400.0f));
            return duel;
        };
        Duel duel = stage(underThreshold(skill));
        REQUIRE(playToPress(duel, skill, mostCalls()));
        CHECK_FALSE(duel.sees(kEnemy)); // it lost sight of the enemy and pressed
        const float yaw = gunfight::wrapped(duel.cmd.yaw);
        CHECK(std::abs(yaw) > 100.0f);
        const float before = distanceToEnemy(duel);
        const glm::vec3 origin = duel.player().origin;
        const GameEvent event = use(duel, skill);
        if (skill.name == "Blink") {
            CHECK(isNearVector(event.pos, origin, 0.01f));
            CHECK(event.pos2.x - event.pos.x < -kFewestShare * skill.row().t2);
            CHECK(distanceToEnemy(duel) > before + kFewestShare * skill.row().t2);
        } else {
            CHECK(isNearVector(event.pos2, originOf(duel, kTeammate), 0.1f));
            CHECK(skills::running(duel.player().tetherEffect).skill == int{skill.id()});
            CHECK(skills::running(playerOf(duel.world, kTeammate).tetherEffect) ==
                  skills::kNotRunning);
            for (int call = 0; call < kTickRate / 2; ++call) {
                botskills::play(duel);
            }
            CHECK(distanceToEnemy(duel) > before + 200.0f);
        }

        Duel healthy = stage(skill.row().t1);
        CHECK_FALSE(playToPress(healthy, skill, 2 * mostCalls()));
    }
}

// Criterion R27, and the worry "a bot travels to a teammate beside the enemy".
TEST_CASE("press: a hurt bot does not use Cord with a teammate beside the enemy only") {
    botskills::requireSureLevel();
    Duel duel = duelOf(cord(), spot(0.0f));
    placeOnGround(duel.world, kTeammate, spot(420.0f, 150.0f));
    botskills::setHealth(duel.world, kUser, underThreshold(cord()));
    duel.show(kEnemy, spot(400.0f));
    CHECK_FALSE(playToPress(duel, cord(), 2 * mostCalls()));
}

// Criterion R27.
TEST_CASE("press: a hurt bot faces the enemy and moves back with Flicker") {
    botskills::requireSureLevel();
    const Skill skill = flicker();
    for (const float health : {underThreshold(skill), skill.row().t1}) {
        CAPTURE(health);
        Duel duel = duelOf(skill, spot(0.0f));
        botskills::setHealth(duel.world, kUser, health);
        duel.show(kEnemy, spot(500.0f, 100.0f)); // beyond the range of the skill
        const bool isHurt = health < skill.row().t1;
        REQUIRE(playToPress(duel, skill, isHurt ? mostCalls() : 2 * mostCalls()) == isHurt);
        if (isHurt) {
            CHECK(duel.sees(kEnemy));
            const float before = distanceToEnemy(duel);
            const GameEvent event = use(duel, skill);
            CHECK(glm::distance(event.pos, event.pos2) > kFewestShare * skill.row().range);
            CHECK(distanceToEnemy(duel) > before + kFewestShare * skill.row().range);
        }
    }
}

// Criterion R27. With no key the push goes along the view (R3).
TEST_CASE("press: Slip pushes the bot where the keys of the same command go") {
    botskills::requireSureLevel();
    const Skill skill = slip();
    for (const float distance : {450.0f, skill.row().t2 + 60.0f}) {
        CAPTURE(distance);
        Duel duel = duelOf(skill);
        duel.show(kEnemy, ahead(distance));
        const bool isNearEnough = distance < skill.row().t2;
        REQUIRE(playToPress(duel, skill, isNearEnough ? mostCalls() : 2 * mostCalls()) ==
                isNearEnough);
        if (isNearEnough) {
            const UserCmd cmd = duel.cmd;
            const glm::vec3 before = duel.player().velocity;
            glm::vec3 way =
                viewForward(cmd.yaw, 0.0f) * cmd.forward + viewRight(cmd.yaw) * cmd.right;
            if (glm::length(way) == 0.0f) {
                way = viewForward(cmd.yaw, 0.0f);
            }
            CAPTURE(cmd.forward);
            CAPTURE(cmd.right);
            static_cast<void>(use(duel, skill));
            CHECK(gainAlong(duel, kUser, before, way) >= kFewestShare * skill.row().amount);
        }
    }
}

// Criterion R27: the travel skills. The teammate for Relay is on the way.
TEST_CASE(
    "press: a bot on a long way uses Drift and Relay and none with an enemy in view (table: 2 "
    "skills)") {
    botskills::requireSureLevel();
    for (const Skill &skill : {drift(), relay()}) {
        CAPTURE(skill.name);
        const auto stage = [&skill](float mateX) {
            Duel duel = travelOf(skill);
            placeOnGround(duel.world, kTeammate, spot(mateX, 60.0f));
            return duel;
        };
        Duel duel = stage(-200.0f);
        REQUIRE(playToPress(duel, skill, mostCalls()));
        const glm::vec3 before = duel.player().origin;
        const PlayerState mate = playerOf(duel.world, kTeammate);
        const GameEvent event = use(duel, skill);
        if (skill.name == "Drift") {
            CHECK(skills::running(duel.player().airEffect).skill == int{skill.id()});
        } else {
            CHECK(event.pos2.x > before.x + skill.row().t2);
            CHECK(glm::distance(event.pos2, mate.origin) < 60.0f); // two boxes that touch
            CHECK(playerOf(duel.world, kTeammate).origin == mate.origin);
            CHECK(overlapCount(duel.world) == 0);
        }

        Duel fight = stage(-200.0f);
        fight.show(kEnemy, spot(-300.0f, -100.0f));
        signature::setHealth(fight.world, kEnemy, signature::kToughHealth); // it stays in view
        CHECK_FALSE(playToPress(fight, skill, 2 * mostCalls()));
        if (skill.name == "Relay") { // the teammate stays behind the bot
            Duel alone = stage(-1000.0f);
            CHECK_FALSE(playToPress(alone, skill, 2 * mostCalls()));
        }
    }
}

// Criterion R27: the areas around a hurt bot.
TEST_CASE("press: a hurt bot hides in Shroud and slows a near enemy with Mire (table: 2 skills)") {
    botskills::requireSureLevel();
    struct Row {
        Skill skill;
        float distance; // of the enemy
        float health;
        bool isPressed;
    };
    const Skill cloud = shroud();
    const Skill slow = mire();
    const std::vector<Row> rows = {
        {cloud, 500.0f, underThreshold(cloud), true},
        {cloud, 500.0f, cloud.row().t1, false},
        {slow, 150.0f, underThreshold(slow), true},
        {slow, 150.0f, slow.row().t1, false},
        {slow, slow.row().t2 + 60.0f, underThreshold(slow), false},
    };
    for (const Row &row : rows) {
        CAPTURE(row.skill.name);
        CAPTURE(row.distance);
        CAPTURE(row.health);
        Duel duel = duelOf(row.skill);
        botskills::setHealth(duel.world, kUser, row.health);
        duel.show(kEnemy, ahead(row.distance));
        REQUIRE(playToPress(duel, row.skill, row.isPressed ? mostCalls() : 2 * mostCalls()) ==
                row.isPressed);
        if (!row.isPressed) {
            continue;
        }
        const glm::vec3 origin = duel.player().origin;
        static_cast<void>(use(duel, row.skill));
        REQUIRE(skills::activeAreas(duel.world) == 1);
        const Area &area = duel.world.state().areas[0];
        CHECK(int{area.skill} == int{row.skill.id()});
        CHECK(isNearVector(area.origin, origin, 0.01f));
        if (row.skill.name == "Shroud") {
            CHECK(isCloudBetween(duel.world.state(), shots::eyeOf(duel.player()),
                                 originOf(duel, kEnemy)));
        } else {
            World without = duel.world;
            skills::setAreas(without, {});
            CHECK(isNear(firstGain(duel.world, kEnemy),
                         firstGain(without, kEnemy) * row.skill.row().amount, 0.1f));
        }
    }
}

// Criterion R27.
TEST_CASE("press: a bot protects itself with Patch and Bulwark and Ward (table)") {
    botskills::requireSureLevel();
    // Patch needs no enemy.
    for (const float health : {underThreshold(patch()), patch().row().t1}) {
        CAPTURE(health);
        Duel duel = duelOf(patch());
        botskills::setHealth(duel.world, kUser, health);
        const bool isHurt = health < patch().row().t1;
        REQUIRE(playToPress(duel, patch(), isHurt ? mostCalls() : 2 * mostCalls()) == isHurt);
        if (isHurt) {
            static_cast<void>(use(duel, patch()));
            CHECK(skills::running(duel.player().healEffect).skill == int{patch().id()});
        }
    }
    // The two others start with a fight, and they reach the teammate beside the bot too.
    for (const Skill &skill : {bulwark(), ward()}) {
        for (const float distance : {500.0f, skill.row().t1 + 60.0f}) {
            CAPTURE(skill.name);
            CAPTURE(distance);
            Duel duel = duelOf(skill);
            placeOnGround(duel.world, kTeammate, ahead(-100.0f));
            duel.show(kEnemy, ahead(distance));
            const bool isNearEnough = distance < skill.row().t1;
            REQUIRE(playToPress(duel, skill, isNearEnough ? mostCalls() : 2 * mostCalls()) ==
                    isNearEnough);
            if (!isNearEnough) {
                continue;
            }
            static_cast<void>(use(duel, skill));
            for (const int slot : {kUser, kTeammate}) {
                CAPTURE(slot);
                const PlayerState &player = playerOf(duel.world, slot);
                const TimedEffect &effect =
                    skill.name == "Ward" ? player.shieldEffect : player.reductionEffect;
                CHECK(skills::running(effect).skill == int{skill.id()});
            }
        }
    }
}

// Criterion R27: the help goes to the teammate of the trigger. The other teammate stands in the
// first view and far from the fight.
TEST_CASE(
    "press: a bot protects the teammate that fights with Plate and Screen (table: 2 skills)") {
    botskills::requireSureLevel();
    for (const Skill &skill : {plate(), screen()}) {
        CAPTURE(skill.name);
        const auto stage = [&skill] {
            Duel duel = duelOf(skill);
            placeOnGround(duel.world, kTeammate, ahead(400.0f) + glm::vec3(0, 200.0f, 0));
            placeOnGround(duel.world, kSecondTeammate, ahead(300.0f) + glm::vec3(0, -100.0f, 0));
            signature::setHealth(duel.world, kTeammate, signature::kToughHealth);
            duel.show(kEnemy, ahead(700.0f) + glm::vec3(0, 200.0f, 0));
            return duel;
        };
        Duel duel = stage();
        REQUIRE(playToPress(duel, skill, mostCalls(), true));
        static_cast<void>(use(duel, skill));
        CHECK(skills::running(playerOf(duel.world, kTeammate).reductionEffect).skill ==
              int{skill.id()});
        CHECK(skills::running(playerOf(duel.world, kSecondTeammate).reductionEffect) ==
              skills::kNotRunning);

        Duel quiet = stage();
        CHECK_FALSE(playToPress(quiet, skill, 2 * mostCalls()));
    }
}

// Criterion R27.
TEST_CASE("press: a bot heals a hurt teammate far away with Spring") {
    botskills::requireSureLevel();
    const Skill skill = spring();
    for (const float health : {underThreshold(skill), skill.row().t1}) {
        CAPTURE(health);
        Duel duel = duelOf(skill);
        placeOnGround(duel.world, kTeammate, ahead(400.0f) + glm::vec3(0.0f, 200.0f, 0.0f));
        placeOnGround(duel.world, kSecondTeammate, ahead(300.0f));
        botskills::setHealth(duel.world, kTeammate, health);
        const bool isHurt = health < skill.row().t1;
        REQUIRE(playToPress(duel, skill, isHurt ? mostCalls() : 2 * mostCalls()) == isHurt);
        if (isHurt) {
            static_cast<void>(use(duel, skill));
            CHECK(skills::running(playerOf(duel.world, kTeammate).healEffect).skill ==
                  int{skill.id()});
            CHECK(skills::running(duel.player().healEffect) == skills::kNotRunning);
        }
    }
}

// Criterion R27, and the worry "Reel pushes the enemies away". One enemy is no group.
TEST_CASE("press: a bot pulls a group toward itself with Reel and leaves one enemy alone") {
    botskills::requireSureLevel();
    const Skill skill = reel();
    REQUIRE(skill.row().t1 == 2.0f);
    for (const bool isGroup : {true, false}) {
        CAPTURE(isGroup);
        Duel duel = duelOf(skill);
        duel.show(kEnemy, ahead(350.0f) + glm::vec3(0.0f, 60.0f, 0.0f));
        if (isGroup) {
            duel.show(kSecondEnemy, ahead(400.0f) + glm::vec3(0.0f, -40.0f, 0.0f));
        }
        REQUIRE(playToPress(duel, skill, isGroup ? mostCalls() : 2 * mostCalls()) == isGroup);
        if (isGroup) {
            const World before = duel.world;
            static_cast<void>(use(duel, skill));
            for (const int slot : {kEnemy, kSecondEnemy}) {
                CAPTURE(slot);
                const PlayerState &enemy = playerOf(before, slot);
                CHECK(gainAlong(duel, slot, enemy.velocity,
                                playerOf(before, kUser).origin - enemy.origin) >=
                      kFewestShare * skill.row().amount);
            }
        }
    }
}

// Criterion R27: the holder of the zone comes from the players in it.
TEST_CASE("press: a bot puts Tar and Surge and Kicker on the zone of the enemy and not on its own "
          "(table: 3 skills)") {
    botskills::requireSureLevel();
    static const gunfight::Place kPlace(
        decide::fieldMap({.spawns = botskills::kTeamSize, .hasZone = true}));
    for (const Skill &skill : {tar(), surge(), kicker()}) {
        for (const int holder : {kEnemy, kTeammate}) {
            CAPTURE(skill.name);
            CAPTURE(holder);
            MatchConfig config = decide::zoneConfig(botskills::kTeamSize, decide::kUnlockSoon);
            config.characters[kUser] = skill.character;
            config.skillsOn = true;
            Duel duel(kPlace, config, kSureLevel);
            botskills::setUp(duel);
            duel.putBot(spot(-450.0f), {.yaw = decide::kEast, .pitch = 0.0f});
            botskills::keepOnly(duel, skill);
            const glm::vec3 place = decide::kZoneCentre + glm::vec3(60.0f, 40.0f, 24.0f);
            placeOnGround(duel.world, holder, place);
            const bool isEnemy = holder == kEnemy;
            const int calls = decide::kUnlockSoon + mostCalls();
            REQUIRE(playToPress(duel, skill, isEnemy ? calls : 2 * calls) == isEnemy);
            CHECK(int{duel.world.state().zoneHolder} == teamOf(holder));
            if (!isEnemy) {
                continue;
            }
            const World before = duel.world;
            const GameEvent event = use(duel, skill);
            const glm::vec3 enemy = playerOf(before, kEnemy).origin;
            const glm::vec3 outward = enemy + kUpward * kPushHeight - decide::kZoneCentre;
            const glm::vec3 velocity = playerOf(before, kEnemy).velocity;
            if (skill.name == "Tar") {
                World without = duel.world;
                skills::setAreas(without, {});
                CHECK(isNear(firstGain(duel.world, kEnemy),
                             firstGain(without, kEnemy) * skill.row().amount, 0.1f));
            } else if (skill.name == "Surge") {
                CHECK(isNearVector(event.pos2, decide::kZoneCentre, 1.0f));
                CHECK(gainAlong(duel, kEnemy, velocity, outward) >=
                      kFewestShare * skill.row().amount);
            } else {
                CHECK(isNearVector(event.pos2, decide::kZoneCentre, 1.0f));
                CHECK(gainAlong(duel, kEnemy, velocity, outward) < 1.0f);
                botskills::play(duel);
                CHECK(gainAlong(duel, kEnemy, velocity, outward) >=
                      kFewestShare * skill.row().amount);
            }
        }
    }
}
