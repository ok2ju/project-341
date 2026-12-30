#include "roster.h"

#include "bots/bot.h"

#include "acceptance/T18-navigation/nav.h"
#include "acceptance/T21-decisions-and-round-plan/decide.h"
#include "acceptance/T22-aiming-and-gunplay/gunfight.h"
#include "acceptance/T30-bot-skill-and-weapon-use/botskills.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

using namespace p341;
using namespace players;
using namespace roster;
using botskills::ahead;
using botskills::botSpot;
using botskills::kSureLevel;
using gunfight::Duel;

// Criterion R25: a whole bot presses each of the twelve skills on the right player or place, and it
// does not press when the trigger is false. The rules of the triggers stand in trigger_test.cpp.

namespace {

constexpr float kFewestShare = 0.8f; // of the speed of a row: friction and gravity take a part

// Every call up to here can hold the press of a skill whose trigger is true (T30).
int mostCalls() {
    return difficultyRow(kSureLevel).reactionTicks + kDecisionTicks + kSkillAimTicks + 1;
}

// Plays until the command of the bot holds the button of `skill`. False: it never did.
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
    return shots::theEvent(duel.world, EventType::SkillUse);
}

// The bot on `botSpot`, and only `skill` is ready.
Duel duelOf(const Skill &skill, int human = decide::kNoHuman) {
    Duel duel(botskills::field(), botskills::skillConfig(skill.character), kSureLevel, kUser,
              human);
    botskills::setUp(duel);
    botskills::keepOnly(duel, skill);
    return duel;
}

glm::vec3 originOf(const Duel &duel, int slot) { return playerOf(duel.world, slot).origin; }

// The gain of `slot` in the tick of the use, along the floor and toward `point`.
float gainToward(const Duel &duel, int slot, glm::vec3 before, glm::vec3 point) {
    const PlayerState &player = playerOf(duel.world, slot);
    const glm::vec2 way = glm::normalize(glm::vec2(point) - glm::vec2(player.origin));
    return glm::dot(glm::vec2(player.velocity - before), way);
}

// One room of 2080 units. The bot goes from the west to the zone in the east. The enemy waits in a
// closed part behind the zone.
const gunfight::Place &longWay() {
    static const gunfight::Place kPlace(
        nav::roomMap(decide::kFieldMins, decide::kFieldMaxs,
                     movement::box({940.0f, -272.0f, 0.0f}, {956.0f, 272.0f, 256.0f}, "wall"),
                     movement::spawn({-960.0f, 0.0f, 24.0f}, decide::kEast, 0) +
                         movement::spawn({1000.0f, 0.0f, 24.0f}, decide::kWest, 1) +
                         movement::entity("zone", "",
                                          movement::box({700.0f, -80.0f, 0.0f},
                                                        {860.0f, 80.0f, 128.0f}, "zone"))));
    return kPlace;
}

Duel travelOf(const Skill &skill) {
    MatchConfig config = decide::zoneConfig(1, decide::kUnlockSoon);
    config.characters[kUser] = skill.character;
    config.skillsOn = true;
    Duel duel(longWay(), config, kSureLevel);
    botskills::keepOnly(duel, skill);
    return duel;
}

} // namespace

// Criterion R25, and the worry "a bot tethers into the next corner".
TEST_CASE("press: a bot on a long way uses Tether and Lift and Sprint and none with an enemy in "
          "view (table: 3 skills)") {
    botskills::requireSureLevel();
    for (const Skill &skill : {tether(), lift(), sprint()}) {
        CAPTURE(skill.name);
        const SkillRow row = skill.row();
        Duel duel = travelOf(skill);
        REQUIRE(playToPress(duel, skill, mostCalls()));
        const PlayerState before = duel.player();
        const GameEvent event = use(duel, skill);
        const PlayerState &bot = duel.player();
        if (skill.name == "Tether") {
            CAPTURE(movement::vec(event.pos2));
            CHECK(std::abs(event.pos2.z) <= 1.0f); // on the floor
            CHECK(event.pos2.x - before.origin.x >= row.t2 - kTetherArriveDistance);
            CHECK(glm::distance(event.pos2, shots::eyeOf(before)) <= row.range + 1.0f);
            CHECK(std::abs(event.pos2.y) <= 80.0f); // on the way to the zone
            CHECK(skills::running(bot.tetherEffect).skill == int{skill.id()});
            CHECK(bot.velocity.x > kFewestShare * row.amount);
        } else if (skill.name == "Lift") {
            CHECK(bot.velocity.z - before.velocity.z >= kFewestShare * row.amount);
        } else {
            CHECK(skills::running(bot.speedEffect).skill == int{skill.id()});
        }
        CHECK_FALSE(botskills::presses(duel, skill)); // one press, one call

        Duel fight = travelOf(skill);
        fight.show(kEnemy, {-300.0f, 0.0f, 24.0f});
        CHECK_FALSE(playToPress(fight, skill, 2 * mostCalls()));
    }
}

// Criterion R25: a belief stops the travel skills before the reaction to it is over. The bot is on
// its way, the skill gets ready right before a decision, and an enemy comes into view then.
TEST_CASE(
    "press: an enemy that the bot has not reacted to stops Tether and Lift and Sprint (table: "
    "3 skills)") {
    for (const Skill &skill : {tether(), lift(), sprint()}) {
        for (const bool hasEnemy : {false, true}) {
            CAPTURE(skill.name);
            CAPTURE(hasEnemy);
            Duel duel = travelOf(skill);
            shots::editPlayer(duel.world, kUser, [](PlayerState &player) {
                player.cooldowns.fill(botskills::kLongTime);
            });
            for (int call = 0; call < 3 * kDecisionTicks || !botskills::isDecisionCall(duel);
                 ++call) {
                botskills::play(duel);
            }
            for (int call = 1; call < kDecisionTicks; ++call) {
                botskills::play(duel);
            }
            REQUIRE(follow::moves(duel.cmd));
            botskills::keepOnly(duel, skill);
            if (hasEnemy) {
                duel.show(kEnemy, duel.player().origin + glm::vec3(500.0f, 0.0f, 0.0f));
            }
            const int calls = difficultyRow(kSureLevel).reactionTicks;
            CHECK(playToPress(duel, skill, calls) == !hasEnemy);
        }
    }
}

// Criterion R25: the skills of a hurt bot, and the start of a fight.
TEST_CASE("press: a bot in a fight uses Hop and Smoke and Blast and Brace (table)") {
    botskills::requireSureLevel();
    struct Row {
        Skill skill;
        float health;
        float distance; // of the enemy
        float turn;     // of the enemy off the first view, degrees
        float healthNot;
        float distanceNot; // no use with this pair
    };
    const auto low = [](const Skill &skill) { return skill.row().t1 - 1.0f; };
    const auto full = static_cast<float>(kFullHealth);
    const std::vector<Row> rows = {
        {hop(), low(hop()), 300.0f, 25.0f, hop().row().t1, 300.0f},
        {smoke(), low(smoke()), 500.0f, 25.0f, smoke().row().t1, 500.0f},
        {blast(), low(blast()), 150.0f, 25.0f, low(blast()), blast().row().t2 + 60.0f},
        {brace(), full, 500.0f, 0.0f, full, brace().row().t1 + 50.0f},
    };
    for (const Row &place : rows) {
        const Skill &skill = place.skill;
        CAPTURE(skill.name);
        const SkillRow row = skill.row();
        Duel duel = duelOf(skill);
        botskills::setHealth(duel.world, kUser, place.health);
        duel.show(kEnemy, botSpot() + viewForward(place.turn, 0.0f) * place.distance);
        REQUIRE(playToPress(duel, skill, mostCalls()));
        const glm::vec3 enemy = originOf(duel, kEnemy);
        const glm::vec3 middle = (duel.player().origin + enemy) * 0.5f;
        const glm::vec3 own = duel.player().velocity;
        const glm::vec3 others = playerOf(duel.world, kEnemy).velocity;
        const GameEvent event = use(duel, skill);
        if (skill.name == "Hop") {
            CHECK(gainToward(duel, kUser, own, enemy) <= -kFewestShare * row.amount);
        } else if (skill.name == "Smoke") {
            constexpr float kMostMiss = 4.0f; // the bot moves between its aim and the use
            CAPTURE(movement::vec(event.pos2));
            CHECK(isNearVector(event.pos2, {middle.x, middle.y, 0.0f}, kMostMiss));
            CHECK(isCloudBetween(duel.world.state(), shots::eyeOf(duel.player()), enemy));
        } else if (skill.name == "Blast") {
            CHECK(gainToward(duel, kEnemy, others, originOf(duel, kUser)) <=
                  -kFewestShare * row.amount);
        } else {
            CHECK(skills::running(duel.player().reductionEffect).skill == int{skill.id()});
        }
        CHECK_FALSE(botskills::presses(duel, skill));

        Duel other = duelOf(skill);
        botskills::setHealth(other.world, kUser, place.healthNot);
        other.show(kEnemy, ahead(place.distanceNot));
        CHECK_FALSE(playToPress(other, skill, 2 * mostCalls()));
    }
}

// Criterion R25: the shield is on the teammate of the trigger. The other teammate stands in the
// first view and far from the fight. In the second row the teammate is the human.
TEST_CASE("press: a bot gives Cover and Canopy to the teammate that fights (table: 2 skills and a "
          "bot or the human)") {
    botskills::requireSureLevel();
    for (const Skill &skill : {cover(), canopy()}) {
        for (const int human : {decide::kNoHuman, kTeammate}) {
            CAPTURE(skill.name);
            CAPTURE(human);
            const auto stage = [&] {
                Duel duel = duelOf(skill, human);
                placeOnGround(duel.world, kTeammate, ahead(400.0f) + glm::vec3(0, 200.0f, 0));
                placeOnGround(duel.world, kSecondTeammate,
                              ahead(300.0f) + glm::vec3(0, -100.0f, 0));
                signature::setHealth(duel.world, kTeammate, signature::kToughHealth);
                duel.show(kEnemy, ahead(700.0f) + glm::vec3(0, 200.0f, 0));
                return duel;
            };
            Duel duel = stage();
            REQUIRE(playToPress(duel, skill, mostCalls(), true));
            static_cast<void>(use(duel, skill));
            const PlayerState &mate = playerOf(duel.world, kTeammate);
            CHECK(mate.shield == static_cast<std::int32_t>(skill.row().amount));
            CHECK(skills::running(mate.shieldEffect).skill == int{skill.id()});
            CHECK(playerOf(duel.world, kSecondTeammate).shield == 0);
            CHECK_FALSE(botskills::presses(duel, skill));

            Duel quiet = stage();
            CHECK_FALSE(playToPress(quiet, skill, 2 * mostCalls()));
        }
    }
}

// Criterion R25.
TEST_CASE("press: a bot heals itself and its teammate with Rally") {
    botskills::requireSureLevel();
    const Skill skill = rally();
    for (const float health : {skill.row().t1 - 1.0f, skill.row().t1}) {
        CAPTURE(health);
        Duel duel = duelOf(skill);
        placeOnGround(duel.world, kTeammate, ahead(-120.0f)); // behind the bot: no aim
        botskills::setHealth(duel.world, kTeammate, health);
        const bool isHurt = health < skill.row().t1;
        REQUIRE(playToPress(duel, skill, isHurt ? mostCalls() : 2 * mostCalls()) == isHurt);
        if (isHurt) {
            static_cast<void>(use(duel, skill));
            for (const int slot : {kUser, kTeammate}) {
                CAPTURE(slot);
                CHECK(skills::running(playerOf(duel.world, slot).healEffect).skill ==
                      int{skill.id()});
            }
            CHECK_FALSE(botskills::presses(duel, skill));
        }
    }
}

// Criterion R25: the point is the floor under the middle of the group, and every enemy goes there.
// A group has `t1` enemies, and one fewer is no group.
TEST_CASE("press: a bot pulls a group together with Drag and leaves a smaller one alone") {
    botskills::requireSureLevel();
    const Skill skill = drag();
    const SkillRow row = skill.row();
    const auto needed = static_cast<std::size_t>(row.t1);
    const std::vector<std::pair<int, glm::vec3>> places = {
        {kEnemy, ahead(500.0f) + glm::vec3(0.0f, 160.0f, 0.0f)},
        {kSecondEnemy, ahead(420.0f) + glm::vec3(0.0f, -20.0f, 0.0f)},
        {kThirdEnemy, ahead(600.0f) + glm::vec3(0.0f, 20.0f, 0.0f)},
    };
    REQUIRE(needed >= 2U);
    REQUIRE(needed <= places.size());
    for (const bool isGroup : {true, false}) {
        CAPTURE(isGroup);
        Duel duel = duelOf(skill);
        const std::size_t shown = isGroup ? needed : needed - 1U;
        for (std::size_t i = 0; i < shown; ++i) {
            duel.show(places[i].first, places[i].second);
        }
        REQUIRE(playToPress(duel, skill, isGroup ? mostCalls() : 2 * mostCalls()) == isGroup);
        if (isGroup) {
            glm::vec3 middle(0.0f);
            std::vector<glm::vec3> before;
            for (std::size_t i = 0; i < shown; ++i) {
                middle += originOf(duel, places[i].first) / static_cast<float>(shown);
                before.push_back(playerOf(duel.world, places[i].first).velocity);
            }
            const GameEvent event = use(duel, skill);
            CAPTURE(movement::vec(event.pos2));
            CHECK(isNearVector(event.pos2, {middle.x, middle.y, 0.0f}, 4.0f));
            for (std::size_t i = 0; i < shown; ++i) {
                CAPTURE(places[i].first);
                CHECK(gainToward(duel, places[i].first, before[i], middle) >=
                      kFewestShare * row.amount);
            }
            CHECK_FALSE(botskills::presses(duel, skill));
        }
    }
}

// Criterion R25: the holder of the zone comes from the players in it.
TEST_CASE("press: a bot puts Snare on the zone of the enemy and not on its own") {
    botskills::requireSureLevel();
    static const gunfight::Place kPlace(
        decide::fieldMap({.spawns = botskills::kTeamSize, .hasZone = true}));
    const Skill skill = snare();
    for (const int holder : {kEnemy, kTeammate}) {
        CAPTURE(holder);
        MatchConfig config = decide::zoneConfig(botskills::kTeamSize, decide::kUnlockSoon);
        config.characters[kUser] = skill.character;
        config.skillsOn = true;
        Duel duel(kPlace, config, kSureLevel);
        botskills::setUp(duel);
        botskills::keepOnly(duel, skill);
        placeOnGround(duel.world, holder, decide::kZoneCentre + glm::vec3(60.0f, 40.0f, 24.0f));
        const bool isEnemy = holder == kEnemy;
        const int calls = decide::kUnlockSoon + mostCalls();
        REQUIRE(playToPress(duel, skill, isEnemy ? calls : 2 * calls) == isEnemy);
        if (isEnemy) {
            const GameEvent event = use(duel, skill);
            CAPTURE(movement::vec(event.pos2));
            CHECK(isNearVector(event.pos2, decide::kZoneCentre, 1.0f));
            CHECK(skills::running(playerOf(duel.world, holder).slowEffect) == skills::kNotRunning);
            botskills::play(duel);
            CHECK(skills::running(playerOf(duel.world, holder).slowEffect).skill ==
                  int{skill.id()});
        }
        CHECK(int{duel.world.state().zoneHolder} == teamOf(holder));
    }
}
