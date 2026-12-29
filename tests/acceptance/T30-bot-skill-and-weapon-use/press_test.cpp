#include "botskills.h"

#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/gunner.h"
#include "bots/skill_use.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/skill.h"
#include "sim/world_state.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

using namespace p341;
using namespace botskills;

namespace {

// Every call up to here can hold the press of a skill whose trigger is true: the reaction, a
// decision and the longest wait for the aim.
int mostCalls(int difficulty) {
    return difficultyRow(difficulty).reactionTicks + kDecisionTicks + kSkillAimTicks + 1;
}

// Plays until the command of the bot holds the button of `skill`. False: it never did.
bool playToPress(Duel &duel, const Skill &skill, int calls) {
    for (int call = 0; call < calls; ++call) {
        play(duel);
        if (presses(duel, skill)) {
            return true;
        }
    }
    return false;
}

// The next tick runs the command with the press, and the skill is used.
GameEvent use(Duel &duel, const Skill &skill) {
    play(duel);
    REQUIRE(skills::uses(duel.world) == skills::useOf(skill, kBot));
    return shots::theEvent(duel.world, EventType::SkillUse);
}

// As many enemies in view as Slow field needs for a group: the first at `first`, the second at
// `second` and each other one a little south of it. Returns the middle of the group on the floor.
glm::vec3 showGroup(Duel &duel, glm::vec3 first, glm::vec3 second) {
    constexpr glm::vec3 kSouth{0.0f, -32.0f, 0.0f};
    const SkillRow row = skills::slowField().row();
    const int count = static_cast<int>(row.t1);
    REQUIRE(count >= 2);
    REQUIRE(count <= kTeamSize);
    REQUIRE(glm::distance(first, second) <= row.t2);
    duel.show(kEnemy, first);
    glm::vec3 sum = first;
    for (int i = 1; i < count; ++i) {
        const glm::vec3 place = second + (kSouth * static_cast<float>(i - 1));
        duel.show(kEnemy + i, place);
        sum += place;
    }
    const glm::vec3 middle = sum / static_cast<float>(count);
    return {middle.x, middle.y, 0.0f};
}

// A hurt teammate that the bot has to turn 150 degrees for.
constexpr float kHurtTurn = 150.0f;

glm::vec3 behindSpot() {
    constexpr float kDistance = 160.0f;
    return ahead(300.0f) + (viewForward(kHurtTurn, 0.0f) * kDistance);
}

// The bot in the middle of the west half with the view to the east. `kMate` stands on `behindSpot`
// with a health under the limit of Mend, and only Mend is ready. No enemy is in view.
void setUpHurtMate(Duel &duel) {
    setUp(duel);
    duel.putBot(ahead(300.0f), {.yaw = decide::kEast, .pitch = 0.0f});
    keepOnly(duel, skills::mend());
    players::placeOnGround(duel.world, kMate, behindSpot());
    setHealth(duel.world, kMate, skills::mend().row().t1 - 1.0f);
}

glm::vec3 mateOrigin(const Duel &duel, int mate = kMate) {
    return playerOf(duel.world, mate).origin;
}

} // namespace

// Criterion R2: Dash. The user is on the floor, so the friction of one tick takes a part.
TEST_CASE("press: Dash goes toward the enemy") {
    constexpr float kFewestShare = 0.8f; // of the speed of the row
    requireSureLevel();
    const Skill skill = skills::dash();
    const SkillRow row = skill.row();
    Duel duel(field(), skillConfig(skill.character), kSureLevel);
    setUp(duel);
    keepOnly(duel, skill);
    // The enemy is off the first view, so the bot has to turn.
    const float distance = (row.t1 + row.t2) * 0.5f;
    duel.show(kEnemy, botSpot() + (viewForward(25.0f, 0.0f) * distance));
    REQUIRE(playToPress(duel, skill, mostCalls(kSureLevel)));
    CHECK(isAt(duel, playerOf(duel.world, kEnemy).origin));

    const glm::vec2 before(duel.player().velocity);
    const glm::vec2 way =
        glm::normalize(glm::vec2(playerOf(duel.world, kEnemy).origin - duel.player().origin));
    static_cast<void>(use(duel, skill));
    const glm::vec2 gain = glm::vec2(duel.player().velocity) - before;
    CHECK(glm::dot(gain, way) >= kFewestShare * row.amount);
    // One press, one call.
    CHECK_FALSE(presses(duel, skill));
}

// Criterion R2: Slow field, decision 135. No enemy of the group stands in the middle.
TEST_CASE("press: Slow field lands on the floor under the group") {
    constexpr float kMostMiss = 1.0f; // plan.md
    requireSureLevel();
    const Skill skill = skills::slowField();
    Duel duel(field(), skillConfig(skill.character), kSureLevel);
    setUp(duel);
    keepOnly(duel, skill);
    const glm::vec3 floor = showGroup(duel, ahead(500.0f) + glm::vec3(0.0f, 180.0f, 0.0f),
                                      ahead(400.0f) + glm::vec3(0.0f, 20.0f, 0.0f));
    REQUIRE(playToPress(duel, skill, mostCalls(kSureLevel)));
    const GameEvent event = use(duel, skill);
    const std::string point = movement::vec(event.pos2);
    CAPTURE(point);
    CHECK(glm::distance(event.pos2, floor) <= kMostMiss);
}

// Criterion R2: Guard and Float need no aim. The press comes in a decision call.
TEST_CASE("press: Guard gives its shield and Float its gravity (table: 2 skills)") {
    requireSureLevel();
    for (const Skill &skill : {skills::guard(), skills::floatSkill()}) {
        CAPTURE(skill.name);
        const SkillRow row = skill.row();
        Duel duel(field(), skillConfig(skill.character), kSureLevel);
        setUp(duel);
        keepOnly(duel, skill);
        const bool isGuard = row.effect == SkillEffect::Shield;
        duel.show(kEnemy, ahead(isGuard ? row.t1 * 0.5f : (row.t1 + row.t2) * 0.5f));
        REQUIRE(playToPress(duel, skill, mostCalls(kSureLevel)));
        CHECK(isDecisionCall(duel));
        static_cast<void>(use(duel, skill));
        if (isGuard) {
            CHECK(duel.player().shield == static_cast<std::int32_t>(row.amount));
        } else {
            CHECK(skills::running(duel.player().gravityEffect).skill == int{skill.id()});
        }
        CHECK_FALSE(presses(duel, skill));
    }
}

// Criterion R2: Shove. The bot is hurt, and the enemy stands near and off the first view.
TEST_CASE("press: Shove pushes the enemy away") {
    constexpr float kFewestShare = 0.8f; // of the speed of the row
    requireSureLevel();
    const Skill skill = skills::shove();
    const SkillRow row = skill.row();
    REQUIRE(row.t1 - 1.0f >= static_cast<float>(kRetreatHealth));
    Duel duel(field(), skillConfig(skill.character), kSureLevel);
    setUp(duel);
    keepOnly(duel, skill);
    setHealth(duel.world, kBot, row.t1 - 1.0f);
    // Outside the cone of the first view.
    duel.show(kEnemy, botSpot() + (viewForward(row.angle + 15.0f, 0.0f) * (row.t2 * 0.6f)));
    REQUIRE(playToPress(duel, skill, mostCalls(kSureLevel)));
    const glm::vec3 enemy = playerOf(duel.world, kEnemy).origin;
    CHECK(isAt(duel, (duel.player().origin + enemy) * 0.5f));
    REQUIRE(glm::length(playerOf(duel.world, kEnemy).velocity) < decide::kRestSpeed);
    const glm::vec3 way = glm::normalize(enemy - duel.player().origin);
    static_cast<void>(use(duel, skill));
    CHECK(glm::dot(playerOf(duel.world, kEnemy).velocity, way) >= kFewestShare * row.amount);
}

// Criterion R2: Mend. The other teammate has full health and stands in the first view, or right
// beside the hurt one as the bot sees them. In the last row the hurt one is the human.
TEST_CASE("press: Mend heals the hurt teammate and not the other one (table: 3 rows)") {
    requireSureLevel();
    const Skill skill = skills::mend();
    REQUIRE(skill.row().angle > 10.0f);
    struct Row {
        std::string name;
        glm::vec3 other;
        int human;
    };
    const glm::vec3 beside =
        ahead(300.0f) + (viewForward(kHurtTurn - 10.0f, 0.0f) * 260.0f); // nearer to the first view
    for (const Row &row :
         {Row{"the other one in the first view", ahead(420.0f), decide::kNoHuman},
          Row{"the other one in the cone of the hurt one", beside, decide::kNoHuman},
          Row{"the human is hurt", ahead(420.0f), kMate}}) {
        CAPTURE(row.name);
        Duel duel(field(), skillConfig(skill.character), kSureLevel, kBot, row.human);
        setUpHurtMate(duel);
        players::placeOnGround(duel.world, kMate2, row.other);
        REQUIRE(playToPress(duel, skill, mostCalls(kSureLevel)));
        CHECK(isAt(duel, mateOrigin(duel)));
        const glm::vec3 hurt = mateOrigin(duel);
        const GameEvent event = use(duel, skill);
        CHECK(event.pos2 == hurt);
        CHECK(skills::running(playerOf(duel.world, kMate).healEffect).skill == int{skill.id()});
        CHECK(skills::running(playerOf(duel.world, kMate2).healEffect) == skills::kNotRunning);
    }
}

// "A press holds the button for one call" (plan.md). The teammate stands in the view, so the view
// arrives in the call of the draw. The commands are dropped, so the skill stays ready.
TEST_CASE("press: a press lasts one call and the next decision gives the next one") {
    constexpr int kDecisions = 4;
    requireSureLevel();
    const Skill skill = skills::mend();
    Duel duel(field(), skillConfig(skill.character), kSureLevel);
    setUp(duel);
    keepOnly(duel, skill);
    players::placeOnGround(duel.world, kMate, ahead(200.0f));
    setHealth(duel.world, kMate, skill.row().t1 - 1.0f);
    senses::look(duel.world, kBot, gunfight::viewTo(duel.player(), mateOrigin(duel)).yaw,
                 gunfight::viewTo(duel.player(), mateOrigin(duel)).pitch);
    loopToBeforeDecision(duel, 1);
    int wrongCalls = 0;
    for (int call = 0; call < kDecisions * kDecisionTicks; ++call) {
        duel.loopStill();
        wrongCalls += presses(duel, skill) != isDecisionCall(duel) ? 1 : 0;
    }
    CHECK(wrongCalls == 0);
}

// "With several waiting skills the first one in the order above has the view" (plan.md). Dash aims
// at the nearest enemy and Slow field at the floor under the group.
TEST_CASE("press: two waiting skills aim one after the other") {
    requireSureLevel();
    const Skill first = skills::dash();
    const Skill second = skills::slowField();
    Duel duel(field(), skillConfig(first.character), kSureLevel);
    setUp(duel);
    const glm::vec3 floor = showGroup(duel, ahead(450.0f) + glm::vec3(0.0f, 180.0f, 0.0f),
                                      ahead(450.0f) + glm::vec3(0.0f, -20.0f, 0.0f));
    int firstCall = -1;
    int secondCall = -1;
    for (int call = 0; call < mostCalls(kSureLevel); ++call) {
        play(duel);
        if (presses(duel, first) && firstCall == -1) {
            firstCall = call;
            CHECK(isAt(duel, playerOf(duel.world, kEnemy2).origin));
        }
        if (presses(duel, second) && secondCall == -1) {
            secondCall = call;
            CHECK(isAt(duel, floor));
        }
    }
    CHECK(firstCall >= 0);
    CHECK(secondCall > firstCall);
}

// "A skill with no aim is pressed in the call of its draw" (plan.md), also when another skill has
// the view. The reaction ends right before the decision that starts the fight, so Dash and Guard
// are drawn in the same call. Guard has no other decision (R7), so a bot that lets it wait loses
// it.
TEST_CASE("press: Guard comes in the call of its draw while Dash turns the view") {
    constexpr int kCallsLeft = 3; // from the end of the reaction to the decision
    requireSureLevel();
    const Skill dash = skills::dash();
    const Skill guard = skills::guard();
    const int reaction = difficultyRow(kSureLevel).reactionTicks;
    REQUIRE(reaction + kCallsLeft < kDecisionTicks);
    const float distance = dash.row().t1 + 50.0f;
    REQUIRE(distance <= dash.row().t2);
    REQUIRE(distance <= guard.row().t1);
    Duel duel(field(), skillConfig(dash.character), kSureLevel);
    setUp(duel);
    loopToBeforeDecision(duel, reaction + kCallsLeft);
    duel.show(kEnemy, botSpot() + (viewForward(45.0f, 0.0f) * distance));
    do {
        duel.loopStill();
        REQUIRE(duel.sees(kEnemy));
        if (!isDecisionCall(duel)) {
            REQUIRE_FALSE(pressesAny(duel));
        }
    } while (!isDecisionCall(duel));
    REQUIRE(duel.gunner().target() == kEnemy);
    REQUIRE(duel.bot.goal().kind == GoalKind::Fight);
    CHECK(presses(duel, guard));
    CHECK_FALSE(presses(duel, dash));
    CHECK(turnOf(duel) > 1.0f);
}

// Night choice 2: the beliefs of a bot count when they are only remembered, and a remembered enemy
// has no reaction. The group is in view for two calls, right before a decision. The view is on the
// floor under the group, so the use is pressed in that decision.
TEST_CASE("press: Slow field goes to a group that the bot only remembers") {
    constexpr int kCallsBefore = 5; // from the first sight to the decision
    constexpr int kSeenCalls = 2;
    requireSureLevel();
    REQUIRE(difficultyRow(kSureLevel).reactionTicks > kCallsBefore + 1);
    const Skill skill = skills::slowField();
    const int count = static_cast<int>(skill.row().t1);
    Duel duel(field(), skillConfig(skill.character), kSureLevel);
    setUp(duel);
    keepOnly(duel, skill);
    loopToBeforeDecision(duel, kCallsBefore + 1);
    const glm::vec3 floor = showGroup(duel, ahead(400.0f) + glm::vec3(0.0f, 180.0f, 0.0f),
                                      ahead(400.0f) + glm::vec3(0.0f, 20.0f, 0.0f));
    const ViewAngles view = gunfight::viewTo(duel.player(), floor);
    senses::look(duel.world, kBot, view.yaw, view.pitch);
    duel.loopStill(kSeenCalls);
    for (int i = 0; i < count; ++i) {
        REQUIRE(duel.sees(kEnemy + i));
        duel.hide(kEnemy + i);
    }
    do {
        REQUIRE_FALSE(pressesAny(duel));
        duel.loopStill();
        REQUIRE_FALSE(duel.sees(kEnemy));
    } while (!isDecisionCall(duel));
    CHECK(presses(duel, skill));
    CHECK(isAt(duel, floor));
}

// Criterion R3. The teammate stands behind the bot. In the second row an enemy in front of the bot
// is the target of its weapon, so the bot turns away from a fight, and it does not fire meanwhile.
TEST_CASE("turn: a bot turns to a skill at its turn speed and presses on arrival (table: "
          "2 scenes and 5 levels)") {
    constexpr int kMostDecisions = 30; // the draws of the lowest level that can fail in a row
    constexpr float kAimOff = 3.0f;    // degrees from the origin of the enemy to its head or body
    const Skill skill = skills::mend();
    for (const bool hasEnemy : {false, true}) {
        CAPTURE(hasEnemy);
        for (int difficulty = kMinDifficulty; difficulty <= kMaxDifficulty; ++difficulty) {
            CAPTURE(difficulty);
            Duel duel(field(), skillConfig(skill.character), difficulty);
            setUpHurtMate(duel);
            if (hasEnemy) {
                setHealth(duel.world, kMate, static_cast<float>(kFullHealth));
                duel.show(kEnemy, ahead(700.0f));
                for (int call = 0;
                     call < 2 * kDecisionTicks + difficultyRow(difficulty).reactionTicks; ++call) {
                    play(duel);
                }
                REQUIRE(duel.gunner().target() == kEnemy);
                setHealth(duel.world, kMate, skill.row().t1 - 1.0f);
            }
            const float limit = turnLimit(difficulty);
            // The bot fires within kFireAngle of the aim of its weapon. That aim is off the enemy
            // by the aim error, here four standard deviations, and by the recoil.
            const float fireLimit = kFireAngle + (4.0f * difficultyRow(difficulty).aimError) +
                                    shots::baseRow().recoilMax + kAimOff;
            int turningCalls = 0; // in a row, toward the teammate, the press included
            float startMiss = 0.0f;
            float largestTurn = 0.0f;
            int wrongFire = 0;
            int arrivedCalls = 0; // the view is on the teammate and the button is up
            bool isPressed = false;
            for (int call = 0; call < kMostDecisions * kDecisionTicks && !isPressed; ++call) {
                play(duel);
                isPressed = presses(duel, skill);
                const float turn = turnOf(duel);
                largestTurn = std::max(largestTurn, turn);
                const float missBefore =
                    gunfight::turnSize(gunfight::viewOf(duel.player()),
                                       gunfight::viewTo(duel.player(), mateOrigin(duel)));
                // A call that brings the view nearer to the teammate by the whole step.
                if (isPressed || missBefore - missOf(duel, mateOrigin(duel)) > limit * 0.9f) {
                    startMiss = turningCalls == 0 ? missBefore : startMiss;
                    ++turningCalls;
                } else {
                    turningCalls = 0; // the turn before was one of the weapon aim
                }
                arrivedCalls += !isPressed && isAt(duel, mateOrigin(duel)) ? 1 : 0;
                const float offEnemy = gunfight::turnSize(
                    gunfight::viewOf(duel.cmd),
                    gunfight::viewTo(duel.player(), playerOf(duel.world, kEnemy).origin));
                wrongFire += gunfight::holds(duel.cmd, kButtonFire) && offEnemy > fireLimit ? 1 : 0;
            }
            REQUIRE(isPressed);
            CHECK(isAt(duel, mateOrigin(duel)));
            CHECK(largestTurn <= limit);
            CHECK(arrivedCalls == 0);
            CHECK(wrongFire == 0);
            CAPTURE(startMiss);
            CAPTURE(turningCalls);
            REQUIRE(startMiss > 90.0f);
            if (!hasEnemy) { // the bot does not move, so the angle to the teammate stays
                // As many calls as the angle needs at the turn speed, and one for the rounding.
                const float step = difficultyRow(difficulty).turnSpeed * kTickSeconds;
                const float wanted = std::ceil(startMiss / step);
                CHECK(std::abs(static_cast<float>(turningCalls) - wanted) <= 1.0f);
            }
            CHECK(use(duel, skill).pos2 == mateOrigin(duel));
        }
    }
}

// Criterion R4. Each row changes the scene when the bot has begun to turn. The first row is the
// contrast.
TEST_CASE("wait: a waiting skill ends with no press when its trigger ends (table: 5 rows)") {
    constexpr int kTurningCalls = 5;
    struct Row {
        std::string name;
        std::function<void(Duel &)> change;
        bool isPress;
    };
    requireSureLevel();
    const Skill skill = skills::mend();
    const float healed = skill.row().t1;
    const std::vector<Row> rows{
        {"no change", [](Duel &) {}, true},
        {"healed", [healed](Duel &duel) { setHealth(duel.world, kMate, healed); }, false},
        {"dead", [](Duel &duel) { players::kill(duel.world, kMate); }, false},
        {"out of sight",
         [](Duel &duel) {
             players::placeOnGround(duel.world, kMate, decide::spawnSpot(0, kMate));
             REQUIRE_FALSE(senses::hasClearRay(duel.world, kBot, kMate));
         },
         false},
        {"the round ends", [](Duel &duel) { rounds::killTeam(duel.world, rounds::kTeamB); }, false},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        MatchConfig config = skillConfig(skill.character);
        config.roundEndTicks = kLongTime;
        Duel duel(field(), config, kSureLevel);
        setUpHurtMate(duel);
        int turningCalls = 0;
        for (int call = 0; call < mostCalls(kSureLevel) && turningCalls < kTurningCalls; ++call) {
            play(duel);
            REQUIRE_FALSE(presses(duel, skill));
            turningCalls += turnOf(duel) > 1.0f ? 1 : 0;
        }
        REQUIRE(turningCalls == kTurningCalls);
        row.change(duel);
        int pressCalls = 0;
        for (int call = 0; call < mostCalls(kSureLevel); ++call) {
            play(duel);
            pressCalls += presses(duel, skill) ? 1 : 0;
        }
        CHECK(pressCalls == (row.isPress ? 1 : 0));
    }
}

// Criterion R4: a skill that ended waits for the next decision. The trigger is false for one call
// only, so a bot that goes on with its old aim turns in the next call.
TEST_CASE("wait: a skill that ended is drawn again in the next decision and not before") {
    requireSureLevel();
    const Skill skill = skills::mend();
    Duel duel(field(), skillConfig(skill.character), kSureLevel);
    setUpHurtMate(duel);
    loopToBeforeDecision(duel, 0);
    REQUIRE(turnOf(duel) > 1.0f);
    play(duel);
    REQUIRE(turnOf(duel) > 1.0f);

    setHealth(duel.world, kMate, skill.row().t1);
    play(duel);
    setHealth(duel.world, kMate, skill.row().t1 - 1.0f);
    int turningCalls = 0;
    do {
        play(duel);
        turningCalls += !isDecisionCall(duel) && turnOf(duel) > gunfight::kAngleTolerance ? 1 : 0;
    } while (!isDecisionCall(duel));
    CHECK(turningCalls == 0);
    CHECK(turnOf(duel) > 1.0f);
    CHECK(playToPress(duel, skill, kSkillAimTicks));
}

// Criterion R4, night choice 4. The commands are dropped, so the view never arrives.
TEST_CASE("wait: a skill waits for its aim for kSkillAimTicks calls at most") {
    requireSureLevel();
    const Skill skill = skills::mend();
    Duel duel(field(), skillConfig(skill.character), kSureLevel);
    setUpHurtMate(duel);
    loopToBeforeDecision(duel, 0); // the call 0 of the wait
    REQUIRE(turnOf(duel) > 1.0f);
    // The first decision after the wait draws again, so the bot turns until the end of its wait and
    // from that decision on.
    const int nextDraw = ((kSkillAimTicks / kDecisionTicks) + 1) * kDecisionTicks;
    REQUIRE(nextDraw - kSkillAimTicks > 2);
    int stillInWait = 0;
    int turnsAfterWait = 0;
    for (int call = 1; call <= nextDraw; ++call) {
        duel.loopStill();
        REQUIRE_FALSE(presses(duel, skill));
        const bool isTurning = turnOf(duel) > gunfight::kAngleTolerance;
        stillInWait += call < kSkillAimTicks - 1 && !isTurning ? 1 : 0;
        turnsAfterWait += call > kSkillAimTicks && call < nextDraw && isTurning ? 1 : 0;
    }
    CHECK(stillInWait == 0);
    CHECK(turnsAfterWait == 0);
    CHECK(turnOf(duel) > 1.0f);
}

// Criterion R5. Mast has an enemy for Float and a hurt teammate for Mend on every call. The first
// row is the contrast: the bot presses both.
TEST_CASE("refusal: a bot presses no skill that it cannot use (table: 7 rows)") {
    requireSureLevel();
    const SkillRow floatRow = skills::floatSkill().row();
    struct Row {
        std::string name;
        std::function<void(MatchConfig &)> configure;
        std::function<void(Duel &)> change;
        bool isPress;
    };
    const auto same = [](MatchConfig &) {};
    const auto nothing = [](Duel &) {};
    const std::vector<Row> rows{
        {"Playing", same, nothing, true},
        {"cooldowns run", same,
         [](Duel &duel) {
             shots::editPlayer(duel.world, kBot,
                               [](PlayerState &player) { player.cooldowns.fill(kLongTime); });
         },
         false},
        {"skillsOn is false", [](MatchConfig &config) { config.skillsOn = false; }, nothing, false},
        {"Freeze", [](MatchConfig &config) { config.freezeTicks = kLongTime; }, nothing, false},
        {"RoundEnd", [](MatchConfig &config) { config.roundEndTicks = kLongTime; },
         [](Duel &duel) {
             skills::editState(duel.world, [](WorldState &state) {
                 state.phase = MatchPhase::RoundEnd;
                 state.phaseTimer = 1;
             });
         },
         false},
        {"no character", [](MatchConfig &config) { config.characters[kBot] = kNone; }, nothing,
         false},
        {"dead", same, [](Duel &duel) { players::kill(duel.world, kBot); }, false},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        MatchConfig config = skillConfig(skills::mast());
        row.configure(config);
        Duel duel(field(), config, kSureLevel);
        setUp(duel);
        duel.show(kEnemy, ahead((floatRow.t1 + floatRow.t2) * 0.5f));
        players::placeOnGround(duel.world, kMate, ahead(200.0f) + glm::vec3(0.0f, 100.0f, 0.0f));
        setHealth(duel.world, kMate, skills::mend().row().t1 - 1.0f);
        row.change(duel);
        bool hasFloat = false;
        bool hasMend = false;
        bool hasAny = false;
        for (int call = 0; call < mostCalls(kSureLevel); ++call) {
            play(duel);
            hasFloat = hasFloat || presses(duel, skills::floatSkill());
            hasMend = hasMend || presses(duel, skills::mend());
            hasAny = hasAny || pressesAny(duel);
        }
        CHECK(hasAny == row.isPress);
        CHECK(hasFloat == row.isPress);
        CHECK(hasMend == row.isPress);
    }
}

// Criterion R7. Guard is ready again before every call. The enemy is seen, hidden and seen again:
// the goal changes to Fight twice, and each change gives one use, in the call of the change. That
// call comes inside the reaction, which does not count for `fight_start` (night choice 3).
TEST_CASE("fight start: Guard comes once for each change of the goal to Fight") {
    constexpr int kFightCalls = 10 * kDecisionTicks;
    requireSureLevel();
    const Skill skill = skills::guard();
    REQUIRE(difficultyRow(kSureLevel).reactionTicks > 5);
    Duel duel(field(), skillConfig(skill.character), kSureLevel);
    setUp(duel);
    for (int fight = 1; fight <= 2; ++fight) {
        CAPTURE(fight);
        loopToBeforeDecision(duel, 5);
        duel.show(kEnemy, ahead(skill.row().t1 * 0.5f));
        GoalKind last = duel.bot.goal().kind;
        REQUIRE(last != GoalKind::Fight);
        int changes = 0;
        int pressCalls = 0;
        int wrongCalls = 0;
        for (int call = 0; call < kFightCalls; ++call) {
            keepOnly(duel, skill);
            duel.loopStill();
            const GoalKind kind = duel.bot.goal().kind;
            const bool isChange = kind == GoalKind::Fight && last != GoalKind::Fight;
            last = kind;
            if (isChange) {
                REQUIRE(duel.gunner().target() == gunfight::kNoTarget); // the reaction runs
            }
            changes += isChange ? 1 : 0;
            pressCalls += presses(duel, skill) ? 1 : 0;
            wrongCalls += presses(duel, skill) != isChange ? 1 : 0;
        }
        CHECK(changes == 1);
        CHECK(pressCalls == 1);
        CHECK(wrongCalls == 0);
        duel.hide(kEnemy);
        duel.loopStill(kSightGapTicks + kDecisionTicks); // the next sight starts a reaction
    }
}

// Criterion R7: the enemy comes into the distance of the row after the start of the fight.
TEST_CASE("fight start: an enemy that comes near later gives no Guard") {
    requireSureLevel();
    const Skill skill = skills::guard();
    Duel duel(field(), skillConfig(skill.character), kSureLevel);
    setUp(duel);
    keepOnly(duel, skill);
    duel.show(kEnemy, ahead(skill.row().t1 + 100.0f));
    duel.loopStill(2 * kDecisionTicks);
    REQUIRE(duel.bot.goal().kind == GoalKind::Fight);
    duel.show(kEnemy, ahead(skill.row().t1 * 0.5f));
    int pressCalls = 0;
    for (int call = 0; call < 3 * kDecisionTicks; ++call) {
        duel.loopStill();
        REQUIRE(duel.bot.goal().kind == GoalKind::Fight);
        pressCalls += presses(duel, skill) ? 1 : 0;
    }
    CHECK(pressCalls == 0);
}

// Criterion R8, decisions 398 and 408. A decision comes inside the reaction, and the enemies stand
// off the view, so a skill that does not wait for the reaction turns the view or is pressed there.
TEST_CASE("reaction: a visible enemy gives no skill before its reaction ends (table: 4 skills)") {
    requireSureLevel();
    const int reaction = difficultyRow(kSureLevel).reactionTicks;
    constexpr int kCallsBefore = 5; // from the first sight to the decision
    REQUIRE(reaction > kCallsBefore + 1);
    for (const Skill &skill :
         {skills::dash(), skills::slowField(), skills::floatSkill(), skills::shove()}) {
        CAPTURE(skill.name);
        const SkillRow row = skill.row();
        Duel duel(field(), skillConfig(skill.character), kSureLevel);
        setUp(duel);
        keepOnly(duel, skill);
        const bool isShove = skill.name == "Shove";
        const bool isGroup = skill.name == "Slow field";
        if (isShove) {
            setHealth(duel.world, kBot, row.t1 - 1.0f);
        }
        loopToBeforeDecision(duel, kCallsBefore + 1);
        const float distance =
            isShove ? row.t2 * 0.5f : (isGroup ? 400.0f : (row.t1 + row.t2) * 0.5f);
        const glm::vec3 first = botSpot() + (viewForward(20.0f, 0.0f) * distance);
        if (isGroup) {
            static_cast<void>(showGroup(duel, first, first + glm::vec3(60.0f, 0.0f, 0.0f)));
        } else {
            duel.show(kEnemy, first);
        }
        int decisions = 0;
        int earlyCalls = 0;
        for (int call = 0; call < reaction; ++call) { // the call 0 is the first sight
            play(duel);
            REQUIRE(duel.sees(kEnemy));
            decisions += isDecisionCall(duel) ? 1 : 0;
            earlyCalls += pressesAny(duel) || turnOf(duel) > gunfight::kAngleTolerance ? 1 : 0;
        }
        REQUIRE(decisions == 1);
        REQUIRE(duel.bot.goal().kind == GoalKind::Fight);
        CHECK(earlyCalls == 0);
        CHECK(playToPress(duel, skill, kDecisionTicks + kSkillAimTicks));
    }
}

// Criterion R8: the reaction runs for each enemy. The bot has reacted to the others of the group,
// and the last one comes into view. The view is on the floor under the group and stays there, so a
// use is pressed in the decision of its draw.
TEST_CASE("reaction: an enemy that joins a group counts after its own reaction") {
    constexpr int kCallsBefore = 5; // from the first sight of the last enemy to the decision
    requireSureLevel();
    const int reaction = difficultyRow(kSureLevel).reactionTicks;
    REQUIRE(reaction > kCallsBefore + 1);
    const Skill skill = skills::slowField();
    const int last = kEnemy + static_cast<int>(skill.row().t1) - 1;
    Duel duel(field(), skillConfig(skill.character), kSureLevel);
    setUp(duel);
    keepOnly(duel, skill);
    const glm::vec3 floor =
        showGroup(duel, ahead(400.0f), ahead(400.0f) + glm::vec3(60.0f, 80.0f, 0.0f));
    const glm::vec3 place = playerOf(duel.world, last).origin;
    duel.hide(last);
    const ViewAngles view = gunfight::viewTo(duel.player(), floor);
    senses::look(duel.world, kBot, view.yaw, view.pitch);
    duel.loopStill(reaction + 1);
    REQUIRE(duel.gunner().target() == kEnemy);
    loopToBeforeDecision(duel, kCallsBefore + 1);
    duel.show(last, place);
    int decisions = 0;
    int earlyPresses = 0;
    for (int call = 0; call < reaction; ++call) { // the call 0 is the first sight
        duel.loopStill();
        REQUIRE(duel.sees(last));
        decisions += isDecisionCall(duel) ? 1 : 0;
        earlyPresses += pressesAny(duel) ? 1 : 0;
    }
    REQUIRE(decisions == 1);
    CHECK(earlyPresses == 0);
    int pressCalls = 0;
    for (int call = 0; call < kDecisionTicks; ++call) {
        duel.loopStill();
        pressCalls += presses(duel, skill) ? 1 : 0;
    }
    CHECK(pressCalls == 1);
}
