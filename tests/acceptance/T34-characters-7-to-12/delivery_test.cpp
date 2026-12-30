#include "newcomers.h"

#include "acceptance/T20-perception/senses.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;
using namespace players;
using namespace newcomers;
using skills::checkNoUse;
using skills::useSkill;
using skills::viewAt;
using skills::viewCmd;

// Where the skills go and whom they reach: `Move`, `AimAlly` for the user, and the spheres of the
// new pairs. The strip is in strip_test.cpp and the teleport in teleport_test.cpp.

namespace {

constexpr glm::vec3 kCentreSpot{0.0f, 0.0f, 24.0f};
constexpr glm::vec3 kThrowSpot{-300.0f, 0.0f, 24.0f};
constexpr glm::vec3 kFloorPoint{0.0f, 0.0f, 0.0f};
constexpr std::int32_t kLong = 1000; // ticks that no case reaches

bool isAroundSelf(const Skill &skill) { return skill.row().delivery == SkillDelivery::AroundSelf; }

// The user of an `AimPoint` skill stands 300 units west of the point on the floor. The user of an
// `AroundSelf` skill is the point.
UserCmd standAlone(World &world, const Skill &skill) {
    sendAwayAllBut(world, {kUser});
    placeOnGround(world, kUser, isAroundSelf(skill) ? kCentreSpot : kThrowSpot);
    return isAroundSelf(skill) ? viewCmd(0.0f, 0.0f)
                               : viewAt(shots::eyeOf(world, kUser), kFloorPoint);
}

glm::vec3 pointOf(const World &world, const Skill &skill, const UserCmd &cmd) {
    return isAroundSelf(skill) ? playerOf(world, kUser).origin
                               : roster::aimedPoint(world, skill, cmd);
}

// On the floor, `distance` units from `point` toward the north or the south.
glm::vec3 atDistance(glm::vec3 point, float distance, float side = 1.0f) {
    const float up = 24.0f - point.z;
    return {point.x, point.y + side * std::sqrt(distance * distance - up * up), 24.0f};
}

void hurtAll(World &world) {
    for (const int slot : skills::kActiveSlots) {
        signature::setHealth(world, slot, 50);
    }
}

} // namespace

// Criterion R3, and the worry "Slip ignores the keys". The user is in the air, so no friction and
// no ground takes a part. A second world gets the same keys without the skill.
TEST_CASE("move: Slip pushes along the keys of the same command and level (table: 8 key directions "
          "and none at 3 pitches)") {
    struct Row {
        float forward, right;
        float turn; // of the push from the yaw, degrees
    };
    constexpr std::array<Row, 9> kRows{{{1, 0, 0},
                                        {1, 1, -45},
                                        {0, 1, -90},
                                        {-1, 1, -135},
                                        {-1, 0, 180},
                                        {-1, -1, 135},
                                        {0, -1, 90},
                                        {1, -1, 45},
                                        {0, 0, 0}}};
    constexpr float kYaw = 30.0f;
    const float amount = slip().row().amount;
    for (const Row &row : kRows) {
        for (const float pitch : {-70.0f, 0.0f, 70.0f}) {
            CAPTURE(row.forward);
            CAPTURE(row.right);
            CAPTURE(pitch);
            SkillWorld round(slip());
            World &world = round.world;
            sendAwayAllBut(world, {kUser});
            placeInAir(world, kUser, {0.0f, 0.0f, 200.0f});
            shots::editPlayer(world, kUser, [](PlayerState &player) {
                player.velocity = glm::vec3(20.0f, -35.0f, 10.0f); // the push adds to it
            });
            World idle = world;
            const glm::vec3 origin = playerOf(world, kUser).origin;
            const glm::vec3 pushed =
                playerOf(world, kUser).velocity + viewForward(kYaw + row.turn, 0.0f) * amount;
            shots::editPlayer(idle, kUser, [pushed](PlayerState &player) {
                player.velocity = pushed; // what the move of the tick starts with
            });
            UserCmd cmd = viewCmd(kYaw, pitch);
            cmd.forward = row.forward;
            cmd.right = row.right;
            advance(idle, kUser, cmd);
            useSkill(world, slip(), cmd);
            CHECK(isNearVector(playerOf(world, kUser).velocity, playerOf(idle, kUser).velocity));
            CHECK(useEvent(world).pos2 == origin);
        }
    }
}

// Criterion R6, and the worry "Cord or Relay moves the teammate and not the user". The teammate has
// the lower and the higher slot of the two that move.
TEST_CASE("ally: Cord and Relay act on the user and leave the teammate alone (table)") {
    for (const Skill &skill : {cord(), relay()}) {
        for (const int user : {kUser, kSecondTeammate}) {
            CAPTURE(skill.name);
            CAPTURE(user);
            SkillWorld round(skill);
            World &world = round.world;
            sendAwayAllBut(world, {});
            placeOnGround(world, user, {-300.0f, 0.0f, 24.0f});
            placeOnGround(world, kTeammate, {200.0f, 40.0f, 24.0f});
            hurtAll(world);
            const glm::vec3 mate = playerOf(world, kTeammate).origin;
            const UserCmd view = viewAt(shots::eyeOf(world, user), mate);
            // The teammate runs away in the tick of the use, before or after the user.
            Commands cmds{};
            cmds[kTeammate] = forwardCmd(90.0f);
            cmds[static_cast<std::size_t>(user)] = view;
            World idle = world;
            idle.tick(cmds);
            cmds[static_cast<std::size_t>(user)].buttons = skill.button();
            world.tick(cmds);
            REQUIRE(skills::uses(world) == skills::useOf(skill, user));
            const glm::vec3 target =
                user < kTeammate ? mate : playerOf(world, kTeammate).origin; // in the use
            CHECK_FALSE(isTouched(world, idle, kTeammate));
            CHECK(playerOf(world, kTeammate).origin == playerOf(idle, kTeammate).origin);
            CHECK(skills::cooldownOf(world, skill, user) == skill.row().cooldownTicks);
            if (skill.row().effect == SkillEffect::Tether) {
                CHECK(isNearVector(useEvent(world).pos2, target));
                CHECK(isNearVector(playerOf(world, user).tetherPoint, target));
                CHECK(skills::running(playerOf(world, user).tetherEffect) ==
                      skills::Running{skill.row().durationTicks, skill.id()});
                CHECK(playerOf(world, user).velocity.x > 0.8f * skill.row().amount);
                // The point stays where the teammate was.
                for (int n = 0; n < 20; ++n) {
                    advance(world, kTeammate, forwardCmd(90.0f));
                }
                CHECK(isNearVector(playerOf(world, user).tetherPoint, target));
            } else {
                CHECK(playerOf(world, user).origin.x > playerOf(idle, user).origin.x + 400.0f);
            }
        }
    }
}

// Criterion R6: the length of a pull of Cord. The design says that it always reaches its teammate.
TEST_CASE("ally: Cord brings the user to a teammate at the end of its range") {
    SkillWorld round(cord());
    World &world = round.world;
    sendAwayAllBut(world, {});
    placeOnGround(world, kUser, {-500.0f, 0.0f, 24.0f});
    const float distance = cord().row().range - 10.0f;
    placeOnGround(world, kTeammate, {-500.0f + distance, 0.0f, 24.0f});
    useSkill(world, cord(), viewAt(shots::eyeOf(world, kUser), playerOf(world, kTeammate).origin));
    rounds::idle(world, cord().row().durationTicks);
    CHECK(skills::running(playerOf(world, kUser).tetherEffect) == skills::kNotRunning);
    CHECK(gapX(playerOf(world, kUser), playerOf(world, kTeammate)) < roster::kTetherArriveDistance);
    CHECK(isClear(world));
}

// Criterion R6: each reason alone, and then the use with nothing in the way.
TEST_CASE("ally: Cord and Relay are not used with no teammate in reach (table: 2 skills and 5 "
          "rows)") {
    struct Row {
        std::string name;
        float distance; // of the teammate
        float turn;     // of the view off the teammate, degrees
        bool isBehindWall;
        bool isBehindCloud;
        bool isDead;
    };
    for (const Skill &skill : {cord(), relay()}) {
        const SkillRow row = skill.row();
        const std::vector<Row> rows = {
            {"beyond the range", row.range + 10.0f, 0.0f, false, false, false},
            {"beside the view", 400.0f, row.angle + 2.0f, false, false, false},
            {"behind a wall", 700.0f, 0.0f, true, false, false},
            {"behind a cloud", 700.0f, 0.0f, false, true, false},
            {"dead", 400.0f, 0.0f, false, false, true},
        };
        for (const Row &place : rows) {
            CAPTURE(skill.name);
            CAPTURE(place.name);
            SkillWorld round(skills::skillConfig(skill.character),
                             place.isBehindWall ? skills::wallArena() : skills::arena());
            World &world = round.world;
            sendAwayAllBut(world, {});
            const glm::vec3 spot{-350.0f, 0.0f, 24.0f};
            placeOnGround(world, kUser, spot);
            placeOnGround(world, kTeammate, spot + glm::vec3(place.distance, 0.0f, 0.0f));
            placeOnGround(world, kEnemy, spot + glm::vec3(300.0f, 0.0f, 0.0f)); // no target
            if (place.isBehindCloud) {
                skills::setAreas(world,
                                 {roster::areaOf(roster::smoke(), kCentreSpot, kUser, kLong)});
            }
            if (place.isDead) {
                kill(world, kTeammate);
            }
            UserCmd cmd = viewAt(shots::eyeOf(world, kUser), playerOf(world, kTeammate).origin);
            cmd.yaw += place.turn;
            checkNoUse(world, skill, cmd);
            // The next press finds the teammate, so nothing else stopped the use.
            placeOnGround(world, kUser, {-900.0f, -500.0f, 24.0f});
            placeOnGround(world, kTeammate, {-500.0f, -500.0f, 24.0f});
            shots::editPlayer(world, kTeammate, [](PlayerState &player) { player.alive = true; });
            advance(world);
            useSkill(world, skill);
        }
    }
}

// Criterion R7. The user walks away, and the area stays.
TEST_CASE("around self: Shroud and Mire lie at the origin of the user and stay there (table)") {
    for (const Skill &skill : {shroud(), mire()}) {
        CAPTURE(skill.name);
        SkillWorld round(skill);
        World &world = round.world;
        sendAwayAllBut(world, {kUser});
        const glm::vec3 origin = playerOf(world, kUser).origin;
        useSkill(world, skill, forwardCmd());
        CHECK(useEvent(world).pos2 == origin);
        constexpr int kTicks = 100;
        for (int n = 0; n < kTicks; ++n) {
            advance(world, kUser, forwardCmd());
        }
        REQUIRE(playerOf(world, kUser).origin.x > origin.x + skill.row().radius);
        REQUIRE(skills::activeAreas(world) == 1);
        const Area &area = world.state().areas[0];
        CHECK(area.origin == origin);
        CHECK(area.way == glm::vec3(0.0f));
        CHECK(int{area.owner} == kUser);
        CHECK(int{area.skill} == int{skill.id()});
        CHECK(area.ticksLeft == skill.row().durationTicks - kTicks);

        // Mire slows at its radius and not beyond. Shroud slows nobody.
        for (const float beyond : {-0.5f, 0.5f}) {
            CAPTURE(beyond);
            World with = world;
            placeOnGround(with, kEnemy, atDistance(origin, skill.row().radius + beyond));
            World without = with;
            skills::setAreas(without, {});
            const bool isSlowed = skill.row().effect == SkillEffect::SlowArea && beyond < 0.0f;
            const float factor = isSlowed ? skill.row().amount : 1.0f;
            CHECK(isNear(firstGain(with, kEnemy), firstGain(without, kEnemy) * factor, 0.01f));
        }
    }
}

// Criterion R7: a real use, and a bot of the other team that looked at the user.
TEST_CASE("around self: a bot loses sight of the user of Shroud") {
    MatchConfig config = neutralMatchConfig();
    config.skillsOn = true;
    config.characters[kEnemy] = shroud().character;
    const MapData map = shots::arena();
    World world;
    shots::startPlaying(world, map, config);
    senses::placeLooking(world, senses::kBot, {-300.0f, 0.0f, 24.0f}, 0.0f);
    senses::placeLooking(world, kEnemy, {300.0f, 0.0f, 24.0f}, 180.0f);
    senses::Mind mind;
    senses::loop(world, mind);
    REQUIRE(senses::seesNow(world, mind.bot, kEnemy));
    UserCmd press = senses::holdStill(world, kEnemy);
    press.buttons = shroud().button();
    senses::loop(world, senses::holdStillBut(world, kEnemy, press), mind);
    REQUIRE(skills::uses(world) == skills::useOf(shroud(), kEnemy));
    senses::loop(world, mind);
    CHECK_FALSE(senses::seesNow(world, mind.bot, kEnemy));
}

// Criterion R8. A second player near the point is always reached, so each row has a use.
TEST_CASE("reach: a sphere counts at the radius and through walls and not for the dead (table: 5 "
          "skills)") {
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
    const std::string wall = movement::box({-64.0f, 90.0f, 0.0f}, {64.0f, 106.0f, 128.0f}, "wall");
    for (const Skill &skill : {surge(), spring(), screen(), bulwark(), ward()}) {
        CAPTURE(skill.name);
        const bool isControl = skill.category == SkillCategory::Control;
        const int wanted = isControl ? kEnemy : kTeammate;
        const int sure = isControl ? kSecondEnemy : kSecondTeammate;
        for (const Row &row : rows) {
            CAPTURE(row.name);
            SkillWorld round(skills::skillConfig(skill.character),
                             skills::arena(row.isBehindWall ? wall : ""));
            World &world = round.world;
            const UserCmd cmd = standAlone(world, skill);
            const glm::vec3 point = pointOf(world, skill, cmd);
            hurtAll(world);
            placeOnGround(world, wanted, atDistance(point, skill.row().radius + row.beyond));
            placeOnGround(world, sure, atDistance(point, 60.0f, -1.0f));
            if (row.isDead) {
                kill(world, wanted);
            }
            World idle = world;
            advance(idle, kUser, cmd);
            useSkill(world, skill, cmd);
            CHECK(isTouched(world, idle, wanted) == row.isReached);
            CHECK(isTouched(world, idle, sure));
            CHECK(isNearVector(useEvent(world).pos2, point));
        }
    }
}

// Criterion R8: the user inside, and nobody in reach.
TEST_CASE("reach: a protect sphere reaches the user inside and one that reaches nobody is not used "
          "(table: 5 skills)") {
    for (const Skill &skill : {surge(), spring(), screen(), bulwark(), ward()}) {
        CAPTURE(skill.name);
        SkillWorld round(skill);
        World &world = round.world;
        const UserCmd away = standAlone(world, skill);
        hurtAll(world);
        const bool isControl = skill.category == SkillCategory::Control;
        // The other team stands at the point and does not count.
        placeOnGround(world, isControl ? kTeammate : kEnemy, atDistance(kFloorPoint, 60.0f, -1.0f));
        const UserCmd down = viewCmd(0.0f, -80.0f); // the point is at the feet of the user
        if (isAroundSelf(skill)) {
            World idle = world;
            advance(idle, kUser, away);
            useSkill(world, skill, away);
            CHECK(isTouched(world, idle, kUser));
            continue;
        }
        checkNoUse(world, skill, away);
        if (isControl) {
            sendAway(world, kTeammate);
            advance(world);
            checkNoUse(world, skill, down); // Surge does not push its user
            placeOnGround(world, kEnemy, atDistance(kFloorPoint, 60.0f));
            advance(world);
            useSkill(world, skill, away);
        } else {
            advance(world);
            World idle = world;
            advance(idle, kUser, down);
            useSkill(world, skill, down);
            CHECK(isTouched(world, idle, kUser));
        }
        CHECK(skills::cooldownOf(world, skill) == skill.row().cooldownTicks);
    }
}

// Criterion R9, and the worry "a skill used in the same tick starts from the old place".
TEST_CASE("three skills in one tick: control and protect start where the movement skill put the "
          "user (table: Pike and Ember)") {
    for (const Skill &move : {blink(), flicker()}) {
        CAPTURE(move.name);
        SkillWorld round(move);
        World &world = round.world;
        sendAwayAllBut(world, {});
        const bool isBlink = move.name == "Blink";
        placeOnGround(world, kUser, {0.0f, 0.0f, 24.0f});
        signature::setHealth(world, kUser, 50);
        const UserCmd cmd = isBlink ? viewAt(shots::eyeOf(world, kUser), {250.0f, 0.0f, 0.0f},
                                             skills::kAllSkillButtons)
                                    : viewCmd(0.0f, -10.0f, skills::kAllSkillButtons);
        const Skill control = isBlink ? tar() : kicker();
        const Skill protect = isBlink ? patch() : screen();
        // The aim point of Screen is near the new place and not near the old one.
        World alone = world;
        UserCmd first = cmd;
        first.buttons = move.button();
        advance(alone, kUser, first);
        const glm::vec3 landing = useEvent(alone).pos2;
        REQUIRE(glm::distance(landing, playerOf(world, kUser).origin) > 200.0f);
        if (!isBlink) {
            placeOnGround(world, kTeammate, landing + glm::vec3(145.0f, 60.0f, 0.0f));
        }

        advance(world, kUser, cmd);
        REQUIRE(skills::uses(world) ==
                skills::useOf(move) + " " + skills::useOf(control) + " " + skills::useOf(protect));
        const std::vector<GameEvent> uses = shots::eventsOf(world, EventType::SkillUse);
        CHECK(isNearVector(uses[0].pos2, landing));
        CHECK(isNearVector(uses[1].pos, landing));
        CHECK(isNearVector(uses[2].pos, landing));
        if (isBlink) {
            CHECK(isNearVector(world.state().areas[0].origin, landing));
            CHECK(skills::running(playerOf(world, kUser).healEffect).skill == int{patch().id()});
        } else {
            const glm::vec3 eye = landing + glm::vec3(0.0f, 0.0f, kEyeHeight);
            const glm::vec3 aimed =
                traceBox(world.map(), eye,
                         skills::along(eye, cmd.yaw, cmd.pitch, kicker().row().range),
                         glm::vec3(0.0f), glm::vec3(0.0f))
                    .end;
            CHECK(isNearVector(world.state().areas[0].origin, aimed));
        }
    }
}

// Criterion A2 (PLAN 14, "Targets"). Everybody is in reach of every skill of the full roster. A
// second world gets the same commands without the press.
TEST_CASE("targets: control acts on enemies only and protect on the own team only (table: both "
          "skills of each character)") {
    constexpr glm::vec3 kMiddle{110.0f, 0.0f, 24.0f};
    constexpr glm::vec3 kNearFloor{60.0f, 0.0f, 0.0f};
    CHECK(characterTable().size() == roster::kNames.size() + kNames.size());
    for (const CharacterRow &character : characterTable()) {
        for (const SkillCategory category : {SkillCategory::Control, SkillCategory::Protect}) {
            const std::string name(character.codeName);
            const Skill skill = roster::skillOf(name, name, category);
            const SkillRow row = skill.row();
            const bool isControl = category == SkillCategory::Control;
            const std::string text = name + (isControl ? " Control" : " Protect");
            CAPTURE(text);
            SkillWorld round(skill);
            World &world = round.world;
            sendAwayAllBut(world, {kUser, kEnemy, kTeammate});
            placeOnGround(world, kUser, kCentreSpot);
            placeOnGround(world, kEnemy, kMiddle - glm::vec3(0.0f, 24.0f, 0.0f));
            placeOnGround(world, kTeammate, kMiddle + glm::vec3(0.0f, 24.0f, 0.0f));
            hurtAll(world);
            World idle = world;
            const glm::vec3 aim = row.delivery == SkillDelivery::AimPoint ? kNearFloor : kMiddle;
            const UserCmd cmd = viewAt(shots::eyeOf(world, kUser), aim);
            advance(idle, kUser, cmd);
            useSkill(world, skill, cmd);

            // Then everybody runs, so a slow shows in the velocity.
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
