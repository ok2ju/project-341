#include "roster.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace roster;
using namespace skills;

// Where a skill goes and whom it reaches: the deliveries `Up`, `Back` and `AroundSelf`, and the
// rule of a sphere for `AroundSelf` and `AimPoint`.

namespace {

// The user of an `AimPoint` skill stands 300 units west of the point on the floor that it aims at.
// The user of an `AroundSelf` skill is the point.
constexpr glm::vec3 kFloorPoint{0.0f, 0.0f, 0.0f};
constexpr glm::vec3 kThrowSpot{-300.0f, 0.0f, 24.0f};
constexpr glm::vec3 kCentreSpot{0.0f, 0.0f, 24.0f};

bool isAroundSelf(const Skill &skill) { return skill.row().delivery == SkillDelivery::AroundSelf; }

// The player that the skill must reach: an enemy for Control and a teammate for Protect.
int wantedSlot(const Skill &skill) {
    return skill.category == SkillCategory::Control ? kEnemy : kTeammate;
}
int secondWantedSlot(const Skill &skill) {
    return skill.category == SkillCategory::Control ? kSecondEnemy : kSecondTeammate;
}

// The user alone in the middle of the room, and the command that aims at the point.
UserCmd standAlone(World &world, const Skill &skill) {
    sendAwayAllBut(world, {kUser});
    const glm::vec3 spot = isAroundSelf(skill) ? kCentreSpot : kThrowSpot;
    placeOnGround(world, kUser, spot);
    return isAroundSelf(skill) ? viewCmd(0.0f, 0.0f)
                               : viewAt(shots::eyeOf(world, kUser), kFloorPoint);
}

glm::vec3 pointOf(const World &world, const Skill &skill, const UserCmd &cmd) {
    return isAroundSelf(skill) ? playerOf(world, kUser).origin : aimedPoint(world, skill, cmd);
}

// On the floor, `distance` units from `point` toward the north or the south.
glm::vec3 atDistance(glm::vec3 point, float distance, float side = 1.0f) {
    const float up = 24.0f - point.z;
    return {point.x, point.y + side * std::sqrt(distance * distance - up * up), 24.0f};
}

std::vector<Skill> sphereSkills() { return {blast(), drag(), rally(), canopy()}; }

} // namespace

// Criterion R3: the direction of `Up` and `Back`, and the point of `SkillUse`.
TEST_CASE("delivery: up is up at any view and back is level and opposite to the yaw (table)") {
    constexpr glm::vec3 kBefore{40.0f, -25.0f, 15.0f}; // an impulse adds to the velocity
    for (const Skill &skill : {lift(), hop()}) {
        CAPTURE(skill.name);
        for (const float yaw : {0.0f, 90.0f, -160.0f}) {
            for (const float pitch : {-60.0f, 0.0f, 60.0f}) {
                CAPTURE(yaw);
                CAPTURE(pitch);
                SkillWorld round(skill);
                World &world = round.world;
                stage(world, 200.0f);
                shots::editPlayer(world, kUser,
                                  [&](PlayerState &player) { player.velocity = kBefore; });
                const glm::vec3 origin = playerOf(world, kUser).origin;
                useSkill(world, skill, viewCmd(yaw, pitch));
                const glm::vec3 direction =
                    skill.row().delivery == SkillDelivery::Up ? kUpward : -viewForward(yaw, 0.0f);
                const glm::vec3 expected =
                    kBefore + direction * skill.row().amount - kUpward * gravityStep(world);
                CHECK(isNearVector(playerOf(world, kUser).velocity, expected));
                CHECK(shots::theEvent(world, EventType::SkillUse).pos2 == origin);
            }
        }
    }
    // From the floor `Up` lifts the user off.
    SkillWorld round(lift());
    useSkill(round.world, lift());
    CHECK_FALSE(playerOf(round.world, kUser).grounded);
    CHECK(playerOf(round.world, kUser).velocity.z > lift().row().amount * 0.9f);

    for (const Skill &skill : {blast(), rally()}) {
        CAPTURE(skill.name);
        SkillWorld around(skill);
        const glm::vec3 origin = playerOf(around.world, kUser).origin;
        useSkill(around.world, skill);
        CHECK(shots::theEvent(around.world, EventType::SkillUse).pos2 == origin);
    }
}

// Criterion R4, and the worry "a skill reaches a player outside its radius". A second player near
// the point is always reached, so each row has a use.
TEST_CASE("reach: a sphere counts once and at the radius and through walls (table: 4 skills)") {
    struct Row {
        std::string name;
        float beyond; // the distance from the point is the radius plus this
        bool isBehindWall;
        bool isDead;
        bool isReached;
    };
    const std::vector<Row> rows = {
        {"just inside the radius", -0.5f, false, false, true},
        {"just outside the radius", 0.5f, false, false, false},
        {"behind a wall", -20.0f, true, false, true},
        {"dead", -20.0f, false, true, false},
    };
    const std::string wall = movement::box({-64.0f, 100.0f, 0.0f}, {64.0f, 116.0f, 128.0f}, "wall");
    for (const Skill &skill : sphereSkills()) {
        CAPTURE(skill.name);
        for (const Row &row : rows) {
            CAPTURE(row.name);
            SkillWorld round(skillConfig(skill.character), arena(row.isBehindWall ? wall : ""));
            World &world = round.world;
            const UserCmd cmd = standAlone(world, skill);
            const glm::vec3 point = pointOf(world, skill, cmd);
            const int wanted = wantedSlot(skill);
            const int sure = secondWantedSlot(skill);
            for (const int slot : kActiveSlots) {
                signature::setHealth(world, slot, 50);
            }
            const float radius = skill.row().radius;
            placeOnGround(world, wanted, atDistance(point, radius + row.beyond));
            placeOnGround(world, sure, atDistance(point, 60.0f, -1.0f));
            if (row.isDead) {
                kill(world, wanted);
            }
            World idle = world;
            advance(idle, kUser, cmd);
            useSkill(world, skill, cmd);
            CHECK(isTouched(world, idle, wanted) == row.isReached);
            CHECK(isTouched(world, idle, sure));
        }
    }
}

// Criterion R4: the reach is tested on the tick of the use only.
TEST_CASE("reach: a player that enters later gets nothing and one that leaves keeps the effect "
          "(table: 4 skills)") {
    for (const Skill &skill : sphereSkills()) {
        CAPTURE(skill.name);
        SkillWorld round(skill);
        World &world = round.world;
        const UserCmd cmd = standAlone(world, skill);
        const glm::vec3 point = pointOf(world, skill, cmd);
        for (const int slot : kActiveSlots) {
            signature::setHealth(world, slot, 50);
        }
        const int late = wantedSlot(skill);
        const int leaving = secondWantedSlot(skill);
        placeOnGround(world, leaving, atDistance(point, 60.0f, -1.0f));
        World idle = world;
        advance(idle, kUser, cmd);
        useSkill(world, skill, cmd);
        const PlayerState reached = playerOf(world, leaving);
        for (World *each : {&world, &idle}) {
            placeOnGround(*each, late, atDistance(point, 60.0f));
            sendAway(*each, leaving);
        }
        constexpr int kTicks = 10;
        rounds::idle(world, kTicks);
        rounds::idle(idle, kTicks);
        CHECK_FALSE(isTouched(world, idle, late));
        if (skill.category == SkillCategory::Protect) {
            const TimedEffect &before = skill.row().effect == SkillEffect::Shield
                                            ? reached.shieldEffect
                                            : reached.healEffect;
            const PlayerState &after = playerOf(world, leaving);
            const TimedEffect &now =
                skill.row().effect == SkillEffect::Shield ? after.shieldEffect : after.healEffect;
            REQUIRE(before.ticksLeft > kTicks);
            CHECK(running(now) == Running{before.ticksLeft - kTicks, skill.id()});
        }
    }
}

// Criterion R4: the two Protect skills reach the user too.
TEST_CASE("reach: rally and canopy reach the user") {
    for (const Skill &skill : {rally(), canopy()}) {
        CAPTURE(skill.name);
        SkillWorld round(skill);
        World &world = round.world;
        sendAwayAllBut(world, {kUser});
        signature::setHealth(world, kUser, 50);
        World idle = world;
        const UserCmd down = viewCmd(0.0f, -80.0f);
        advance(idle, kUser, down);
        useSkill(world, skill, down);
        CHECK(isTouched(world, idle, kUser));
    }
}

// Criterion R5, and the worry "a skill starts its cooldown with no target".
TEST_CASE("reach: a sphere that reaches nobody is not used and starts no cooldown (table)") {
    for (const Skill &skill : {blast(), drag(), canopy()}) {
        CAPTURE(skill.name);
        SkillWorld round(skill);
        World &world = round.world;
        const UserCmd cmd = standAlone(world, skill);
        const glm::vec3 point = pointOf(world, skill, cmd);
        const int wanted = wantedSlot(skill);
        const int wrong = skill.category == SkillCategory::Control ? kTeammate : kEnemy;
        const float radius = skill.row().radius;
        placeOnGround(world, wrong, atDistance(point, 60.0f, -1.0f));
        placeOnGround(world, wanted, atDistance(point, radius + 0.5f));
        checkNoUse(world, skill, cmd);
        // The next press finds a target, so nothing else stopped the use.
        placeOnGround(world, wanted, atDistance(point, radius - 0.5f));
        advance(world, kUser, cmd);
        useSkill(world, skill, cmd);
        CHECK(cooldownOf(world, skill) == skill.row().cooldownTicks);
    }
}

// Criterion A2 (PLAN 14, "Targets"), and the worry "a skill reaches the wrong team". Everybody is
// in reach of every skill. A second world gets the same commands without the press.
TEST_CASE("targets: control acts on enemies only and protect on the own team only (table: both "
          "skills of 6 characters)") {
    constexpr glm::vec3 kMiddle{110.0f, 0.0f, 24.0f};
    constexpr glm::vec3 kNearFloor{60.0f, 0.0f, 0.0f};
    for (const std::string_view name : kNames) {
        for (const SkillCategory category : {SkillCategory::Control, SkillCategory::Protect}) {
            const Skill skill = roster::skillOf(std::string(name), name, category);
            const SkillRow row = skill.row();
            const std::string text =
                skill.name + (category == SkillCategory::Control ? " Control" : " Protect");
            CAPTURE(text);
            SkillWorld round(skill);
            World &world = round.world;
            sendAwayAllBut(world, {kUser, kEnemy, kTeammate});
            placeOnGround(world, kUser, kCentreSpot);
            placeOnGround(world, kEnemy, kMiddle - glm::vec3(0.0f, 24.0f, 0.0f));
            placeOnGround(world, kTeammate, kMiddle + glm::vec3(0.0f, 24.0f, 0.0f));
            for (const int slot : {kUser, kEnemy, kTeammate}) {
                signature::setHealth(world, slot, 50);
            }
            World idle = world;
            const glm::vec3 aim = row.delivery == SkillDelivery::AimPoint ? kNearFloor : kMiddle;
            const UserCmd cmd = viewAt(shots::eyeOf(world, kUser), aim);
            advance(idle, kUser, cmd);
            useSkill(world, skill, cmd);

            // Then everybody runs apart, so a slow shows in the velocity.
            const bool isControl = category == SkillCategory::Control;
            bool isUserTouched = isTouched(world, idle, kUser);
            bool isTeammateTouched = isTouched(world, idle, kTeammate);
            bool isEnemyTouched = isTouched(world, idle, kEnemy);
            for (int n = 0; n < 3; ++n) {
                Commands cmds{};
                cmds[kUser] = forwardCmd(180.0f);
                cmds[kEnemy] = forwardCmd(-90.0f);
                cmds[kTeammate] = forwardCmd(90.0f);
                world.tick(cmds);
                idle.tick(cmds);
                isUserTouched = isUserTouched || isTouched(world, idle, kUser);
                isTeammateTouched = isTeammateTouched || isTouched(world, idle, kTeammate);
                isEnemyTouched = isEnemyTouched || isTouched(world, idle, kEnemy);
            }
            if (isControl) {
                CHECK_FALSE(isUserTouched);
                CHECK_FALSE(isTeammateTouched);
            } else {
                CHECK_FALSE(isEnemyTouched);
            }
            if (row.effect == SkillEffect::VisionCloud) { // it blocks the sight of both teams
                const glm::vec3 user = playerOf(world, kUser).origin;
                const glm::vec3 enemy = playerOf(world, kEnemy).origin;
                CHECK(isCloudBetween(world.state(), user, enemy));
                CHECK(isCloudBetween(world.state(), enemy, user));
                CHECK_FALSE(isCloudBetween(idle.state(), user, enemy));
                CHECK_FALSE(isEnemyTouched);
            } else if (isControl) {
                CHECK(isEnemyTouched);
            } else if (row.delivery == SkillDelivery::Self) {
                CHECK(isUserTouched);
                CHECK_FALSE(isTeammateTouched);
            } else {
                CHECK(isTeammateTouched);
            }
        }
    }
}
