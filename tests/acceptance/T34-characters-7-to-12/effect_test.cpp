#include "newcomers.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace newcomers;
using skills::kNotRunning;
using skills::Running;
using skills::running;
using skills::useSkill;
using skills::viewAt;
using skills::viewCmd;

// The air factor, the pull and the pushes with their centres, the knockback trigger, and the rules
// for several reductions and several slows.

namespace {

constexpr glm::vec3 kRaise{0.0f, 0.0f, kPushHeight};
constexpr glm::vec3 kTrap{0.0f, 0.0f, 0.0f};

// The horizontal speed that slot 0 gains in one tick of full forward from rest.
float gainFrom(World world, bool isOnGround) {
    place(world, kUser, {-600.0f, 0.0f, isOnGround ? 24.0f : 200.0f}, isOnGround);
    advance(world, kUser, forwardCmd());
    return skills::flatSpeed(world, kUser);
}

// The speed after `ticks` in the air with the best strafe angle of the test of PLAN 6 (T06), for
// the air acceleration of the running effect.
float strafeSpeed(World world, int ticks, float accel) {
    placeInAir(world, kUser, {-900.0f, 0.0f, 480.0f - 24.0f - 32.0f});
    shots::editPlayer(world, kUser,
                      [](PlayerState &player) { player.velocity = glm::vec3(320.0f, 0.0f, 0.0f); });
    const MoveTuning move;
    for (int n = 0; n < ticks; ++n) {
        const glm::vec3 velocity = playerOf(world, kUser).velocity;
        const float speed = skills::flatSpeed(world, kUser);
        const float best = move.maxSpeed * (1.0f - accel * kTickSeconds);
        const float lead = std::acos(std::min(best / speed, 1.0f));
        const float yaw = std::atan2(velocity.y, velocity.x) + lead;
        advance(world, kUser, forwardCmd(glm::degrees(yaw)));
        REQUIRE_FALSE(playerOf(world, kUser).grounded);
    }
    return skills::flatSpeed(world, kUser);
}

// A waiting trigger of slot 0 at `kTrap`, and nobody near it.
void setTrap(World &world, std::int32_t ticks) {
    sendAwayAllBut(world, {});
    skills::setAreas(world, {roster::areaOf(kicker(), kTrap, kUser, ticks)});
}

// On the floor, `distance` units from `kTrap` toward the north or the south.
glm::vec3 atTrap(float distance, float side = 1.0f) {
    return {0.0f, side * std::sqrt(distance * distance - 24.0f * 24.0f), 24.0f};
}

glm::vec3 pushFrom(glm::vec3 centre, glm::vec3 origin, float amount) {
    return glm::normalize(origin + kRaise - centre) * amount;
}

} // namespace

// Criterion R13, and the worry "the air factor also changes the ground or the config".
TEST_CASE("air factor: one air move gains its share for exactly its duration and the ground does "
          "not change (table: 2 config values)") {
    for (const float airAccel : {1.0f, 0.5f}) {
        CAPTURE(airAccel);
        MatchConfig config = skills::skillConfig(drift().character);
        config.move.airAccel = airAccel;
        SkillWorld round(config);
        World &world = round.world;
        sendAwayAllBut(world, {kUser});
        const float amount = drift().row().amount;
        const float air = gainFrom(world, false);
        const float ground = gainFrom(world, true);
        REQUIRE(isNear(air, airAccel * kTickSeconds * config.move.maxSpeed, 0.01f));
        const World plain = world;
        useSkill(world, drift()); // move 1 of the duration
        CHECK(running(playerOf(world, kUser).airEffect) ==
              Running{drift().row().durationTicks, drift().id()});
        CHECK(isNear(gainFrom(world, false), air * amount, 0.01f));
        CHECK(isNear(gainFrom(world, true), ground, 0.01f));
        CHECK(world.config().move.airAccel == airAccel);

        rounds::idle(world, drift().row().durationTicks - 2);
        CHECK(isNear(gainFrom(world, false), air * amount, 0.01f)); // the last move
        advance(world);
        CHECK(isNear(gainFrom(world, false), air, 0.01f));

        // The first move of the use itself.
        World first = plain;
        placeInAir(first, kUser, {-600.0f, 0.0f, 200.0f});
        useSkill(first, drift(), forwardCmd());
        CHECK(isNear(skills::flatSpeed(first, kUser), air * amount, 0.01f));
    }
}

// Criterion R13: the steady speed, and the strafe of PLAN 6.
TEST_CASE("air factor: the steady speed on the ground stays and a strafe ends faster") {
    SkillWorld round(drift());
    World &world = round.world;
    sendAwayAllBut(world, {kUser});
    const World plain = world;
    useSkill(world, drift());
    World running = world;
    placeOnGround(running, kUser, {-900.0f, 0.0f, 24.0f});
    for (int n = 0; n < 150; ++n) {
        advance(running, kUser, forwardCmd());
    }
    REQUIRE(playerOf(running, kUser).airEffect.ticksLeft > 0);
    CHECK(isNear(skills::flatSpeed(running, kUser), MoveTuning{}.maxSpeed, 0.5f));

    constexpr int kTicks = 60;
    const float normal = strafeSpeed(plain, kTicks, 1.0f);
    CHECK(isNear(normal, 447.6f, 4.5f)); // the value of PLAN 6
    CHECK(strafeSpeed(world, kTicks, drift().row().amount) > normal + 50.0f);
}

// Criterion R13: `pm_aircontrol` turns the velocity as without the effect. The speed along the wish
// is over the max speed, so the air acceleration adds nothing and only the control acts.
TEST_CASE("air factor: the extra air control does not change") {
    const auto velocityAfter = [](float airControl, bool hasEffect) {
        MatchConfig config = skills::skillConfig(drift().character);
        config.move.airControl = airControl;
        SkillWorld round(config);
        World &world = round.world;
        sendAwayAllBut(world, {kUser});
        placeInAir(world, kUser, {-600.0f, 0.0f, 200.0f});
        shots::editPlayer(world, kUser, [&](PlayerState &player) {
            player.velocity = glm::vec3(2.0f * config.move.maxSpeed, 0.0f, 0.0f);
            if (hasEffect) {
                player.airEffect = skills::effectOf(drift(), 10);
            }
        });
        advance(world, kUser, forwardCmd(20.0f));
        return playerOf(world, kUser).velocity;
    };
    constexpr float kStrong = 150.0f; // PLAN 6
    const glm::vec3 normal = velocityAfter(kStrong, false);
    REQUIRE(normal.y > velocityAfter(0.0f, false).y + 1.0f); // the control acts
    CHECK(velocityAfter(kStrong, true) == normal);
}

// Criterion R14, and the worry "Reel pushes the enemies away". One enemy is near and one is far,
// and both are nearer than the end of the cone.
TEST_CASE("pull with a cone: each enemy gains direction times amount toward the user") {
    SkillWorld round(reel());
    World &world = round.world;
    sendAwayAllBut(world, {});
    placeInAir(world, kUser, {0.0f, 0.0f, 200.0f});
    placeInAir(world, kEnemy, {100.0f, 20.0f, 190.0f});
    placeInAir(world, kSecondEnemy, {400.0f, -90.0f, 260.0f});
    placeInAir(world, kThirdEnemy, {-200.0f, 0.0f, 200.0f}); // behind the user
    shots::editPlayer(world, kEnemy, [](PlayerState &player) {
        player.velocity = glm::vec3(-30.0f, 20.0f, 10.0f); // the pull adds to it
    });
    World idle = world;
    const glm::vec3 user = playerOf(world, kUser).origin;
    advance(idle);
    useSkill(world, reel());
    for (const int slot : {kEnemy, kSecondEnemy}) {
        CAPTURE(slot);
        // A second world that never ran has the places before the tick.
        const glm::vec3 raised = (slot == kEnemy ? glm::vec3(100.0f, 20.0f, 190.0f)
                                                 : glm::vec3(400.0f, -90.0f, 260.0f)) +
                                 kRaise;
        const glm::vec3 gain = roster::gainOf(world, idle, slot);
        CHECK(isNearVector(gain, glm::normalize(user - raised) * reel().row().amount));
        CHECK(gain.x < -100.0f);
    }
    CHECK_FALSE(isTouched(world, idle, kThirdEnemy));
    CHECK_FALSE(isTouched(world, idle, kUser));
}

// Criterion R14: no direction is left when the raised origin is the origin of the user. The two
// boxes overlap there, which a restored state allows. The cone looks down at the enemy.
TEST_CASE("pull with a cone: with no direction nothing changes") {
    SkillWorld round(reel());
    World &world = round.world;
    sendAwayAllBut(world, {});
    placeInAir(world, kUser, {0.0f, 0.0f, 200.0f});
    placeInAir(world, kEnemy, {0.0f, 0.0f, 200.0f - kPushHeight});
    const UserCmd down = viewCmd(0.0f, -89.0f);
    World idle = world;
    advance(idle, kUser, down);
    useSkill(world, reel(), down);
    CHECK_FALSE(isTouched(world, idle, kEnemy));
}

// Criteria R14 and R15: Shove and Blast keep the user as their centre, and Surge has its point. The
// enemy stands between the user and the point.
TEST_CASE("knockback: a cone and a sphere around the user push away from the user and Surge from "
          "its point (table)") {
    const auto gainOf = [](const Skill &skill, glm::vec3 enemy, const glm::vec3 *aim) {
        SkillWorld round(skill);
        World &world = round.world;
        sendAwayAllBut(world, {});
        placeInAir(world, kUser, {-150.0f, 0.0f, 100.0f});
        placeInAir(world, kEnemy, enemy);
        const UserCmd cmd = viewAt(shots::eyeOf(world, kUser), aim == nullptr ? enemy : *aim);
        World idle = world;
        advance(idle, kUser, cmd);
        useSkill(world, skill, cmd);
        return roster::gainOf(world, idle, kEnemy);
    };
    constexpr glm::vec3 kUserSpot{-150.0f, 0.0f, 100.0f};
    constexpr glm::vec3 kBetween{0.0f, 30.0f, 80.0f};
    for (const Skill &skill : {skills::shove(), roster::blast()}) {
        CAPTURE(skill.name);
        const glm::vec3 gain = gainOf(skill, kBetween, nullptr);
        CHECK(isNearVector(gain, pushFrom(kUserSpot, kBetween, skill.row().amount)));
        CHECK(gain.x > 0.0f);
    }
    const glm::vec3 point{100.0f, 0.0f, 0.0f}; // on the floor behind the enemy
    const glm::vec3 gain = gainOf(surge(), kBetween, &point);
    CHECK(isNearVector(gain, pushFrom(point, kBetween, surge().row().amount), 0.2f));
    CHECK(gain.x < 0.0f); // toward the user

    // The raised origin of the enemy is on the point: the push goes straight up.
    SkillWorld round(surge());
    World &world = round.world;
    sendAwayAllBut(world, {});
    placeInAir(world, kUser, {-500.0f, 0.0f, 200.0f});
    const UserCmd level = viewCmd(0.0f, 0.0f); // the point is in the air at the range
    const glm::vec3 end = roster::aimedPoint(world, surge(), level);
    placeInAir(world, kEnemy, end - kRaise);
    REQUIRE(playerOf(world, kEnemy).origin + kRaise == end);
    World idle = world;
    advance(idle, kUser, level);
    useSkill(world, surge(), level);
    CHECK(isNearVector(roster::gainOf(world, idle, kEnemy), kUpward * surge().row().amount));
}

// Criterion R16, and the worry "Kicker fires for its own team or without a push".
TEST_CASE("knockback trigger: it waits for its own team and an enemy fires it (both sides of the "
          "radius)") {
    SkillWorld round(kicker());
    World &world = round.world;
    setTrap(world, kicker().row().durationTicks);
    placeOnGround(world, kUser, {-40.0f, 0.0f, 24.0f});
    placeOnGround(world, kTeammate, {40.0f, 0.0f, 24.0f});
    placeOnGround(world, kThirdEnemy, atTrap(60.0f, -1.0f)); // inside and dead
    kill(world, kThirdEnemy);
    const float radius = kicker().row().radius;
    placeOnGround(world, kEnemy, atTrap(radius + 0.5f));
    constexpr int kWait = 10;
    rounds::idle(world, kWait);
    CHECK(world.state().areas[0].ticksLeft == kicker().row().durationTicks - kWait);
    CHECK(glm::length(playerOf(world, kEnemy).velocity) < 1.0f);

    placeOnGround(world, kEnemy, atTrap(radius - 0.5f));
    placeInAir(world, kSecondEnemy, {30.0f, 90.0f, 40.0f}); // inside too
    World idle = world;
    skills::setAreas(idle, {});
    const glm::vec3 first = playerOf(world, kEnemy).origin;
    const glm::vec3 second = playerOf(world, kSecondEnemy).origin;
    const float amount = kicker().row().amount;
    // The push comes before the move: the world without the trigger gets it by hand.
    shots::editPlayer(idle, kEnemy, [&](PlayerState &player) {
        player.velocity += pushFrom(kTrap, first, amount);
    });
    shots::editPlayer(idle, kSecondEnemy, [&](PlayerState &player) {
        player.velocity += pushFrom(kTrap, second, amount);
    });
    advance(world);
    advance(idle);
    CHECK(skills::activeAreas(world) == 0);
    for (const int slot : {kEnemy, kSecondEnemy}) {
        CAPTURE(slot);
        CHECK(isNearVector(playerOf(world, slot).velocity, playerOf(idle, slot).velocity));
        CHECK(isNearVector(playerOf(world, slot).origin, playerOf(idle, slot).origin));
        CHECK(running(playerOf(world, slot).slowEffect) == kNotRunning); // it slows nobody
    }
    CHECK(glm::distance(playerOf(world, kEnemy).origin, first) > 2.0f);
    for (const int slot : {kUser, kTeammate, kThirdEnemy}) {
        CAPTURE(slot);
        CHECK_FALSE(isTouched(world, idle, slot));
    }

    // It fires once.
    const glm::vec3 before = playerOf(world, kSecondEnemy).velocity;
    placeOnGround(world, kSecondEnemy, atTrap(60.0f));
    advance(world);
    CHECK(before != glm::vec3(0.0f));
    CHECK(glm::length(playerOf(world, kSecondEnemy).velocity) < 1.0f);
}

// Criterion R16: a real use beside an enemy, the end of the wait, and `RoundEnd`.
TEST_CASE("knockback trigger: an enemy that already stands there fires it in the next tick") {
    SkillWorld round(kicker());
    World &world = round.world;
    sendAwayAllBut(world, {kUser, kEnemy});
    const glm::vec3 enemy = playerOf(world, kEnemy).origin;
    const UserCmd cmd = viewAt(shots::eyeOf(world, kUser), {0.0f, -40.0f, 0.0f});
    useSkill(world, kicker(), cmd);
    CHECK(skills::activeAreas(world) == 1);
    CHECK(world.state().areas[0].ticksLeft == kicker().row().durationTicks);
    CHECK(playerOf(world, kEnemy).velocity == glm::vec3(0.0f)); // not in the tick of the use
    CHECK(playerOf(world, kEnemy).origin == enemy);
    advance(world);
    CHECK(skills::activeAreas(world) == 0);
    CHECK(playerOf(world, kEnemy).velocity.y > 0.5f * kicker().row().amount);
}

// The design: with no direction the push goes straight up. The trigger hangs in the air, so the
// raised origin of the enemy can be on its centre.
TEST_CASE("knockback trigger: with no direction it pushes straight up") {
    SkillWorld round(kicker());
    World &world = round.world;
    sendAwayAllBut(world, {});
    const glm::vec3 enemy{0.0f, 0.0f, 200.0f};
    placeInAir(world, kEnemy, enemy);
    World idle = world;
    shots::editPlayer(idle, kEnemy, [](PlayerState &player) {
        player.velocity += kUpward * kicker().row().amount;
    });
    skills::setAreas(world, {roster::areaOf(kicker(), enemy + kRaise, kUser, 100)});
    advance(world);
    advance(idle);
    CHECK(skills::activeAreas(world) == 0);
    CHECK(isNearVector(playerOf(world, kEnemy).velocity, playerOf(idle, kEnemy).velocity));
}

TEST_CASE("knockback trigger: it ends after its duration without firing and fires in RoundEnd") {
    for (const bool isInTime : {true, false}) {
        CAPTURE(isInTime);
        SkillWorld round(kicker());
        World &world = round.world;
        setTrap(world, isInTime ? 2 : 1);
        placeOnGround(world, kEnemy, atTrap(60.0f));
        advance(world);
        CHECK(skills::activeAreas(world) == 0);
        CHECK((glm::length(playerOf(world, kEnemy).velocity) > 100.0f) == isInTime);
    }
    SkillWorld round(kicker());
    World &world = round.world;
    sendAwayAllBut(world, {});
    rounds::winRound(world, rounds::kTeamA);
    REQUIRE(world.state().phase == MatchPhase::RoundEnd);
    // Its owner is an enemy of the one team that still lives.
    skills::setAreas(world, {roster::areaOf(kicker(), kTrap, kEnemy, 100)});
    placeOnGround(world, kUser, atTrap(60.0f));
    advance(world);
    REQUIRE(world.state().phase == MatchPhase::RoundEnd);
    CHECK(skills::activeAreas(world) == 0);
    CHECK(glm::length(playerOf(world, kUser).velocity) > 100.0f);
}

// Criterion R17, and the worry "a short reduction cuts a longer one or a weak one replaces a strong
// one". The skill that comes second acts on a user with a running one.
TEST_CASE("damage reduction: the larger one and then the longer one stays (table: 6 pairs)") {
    struct Row {
        std::string name;
        Skill running;
        std::int32_t ticksLeft; // after the tick of the use
        Skill used;             // by the user of its character
        bool isReplaced;
    };
    const std::int32_t brace = roster::brace().row().durationTicks;
    const std::int32_t screenTicks = screen().row().durationTicks;
    const std::vector<Row> rows = {
        {"a smaller one under a larger one", roster::brace(), 5, bulwark(), false},
        {"a larger one over a smaller one with more ticks", bulwark(),
         bulwark().row().durationTicks, screen(), true},
        {"an equal one with fewer ticks", roster::brace(), brace, screen(), false},
        {"an equal one with one tick fewer", roster::brace(), screenTicks + 1, screen(), false},
        {"an equal one with one tick more", roster::brace(), screenTicks - 1, screen(), true},
        {"an equal one with more ticks from a teammate", screen(), 5, plate(), true},
    };
    REQUIRE(bulwark().row().amount < roster::brace().row().amount);
    REQUIRE(plate().row().amount == roster::brace().row().amount);
    REQUIRE(screen().row().amount == roster::brace().row().amount);
    REQUIRE(screenTicks < bulwark().row().durationTicks);
    for (const Row &row : rows) {
        CAPTURE(row.name);
        SkillWorld round(row.used);
        World &world = round.world;
        sendAwayAllBut(world, {kUser, kEnemy});
        placeOnGround(world, kTeammate, {-300.0f, 200.0f, 24.0f}); // the user is not in the way
        // Plate goes to the teammate. The others reach the user too.
        const int target = row.used.row().delivery == SkillDelivery::AimAlly ? kTeammate : kUser;
        const float full = damageNow(world, kEnemy, target);
        shots::editPlayer(world, target, [&row](PlayerState &player) {
            player.reductionEffect = skills::effectOf(row.running, row.ticksLeft + 1);
        });
        const UserCmd cmd = target == kTeammate ? viewAt(shots::eyeOf(world, kUser),
                                                         playerOf(world, kTeammate).origin)
                                                : viewCmd(0.0f, -80.0f);
        useSkill(world, row.used, cmd);
        const Skill &expected = row.isReplaced ? row.used : row.running;
        const std::int32_t ticks = row.isReplaced ? row.used.row().durationTicks : row.ticksLeft;
        CHECK(running(playerOf(world, target).reductionEffect) == Running{ticks, expected.id()});
        const float reduced = std::floor(full * (1.0f - expected.row().amount));
        CHECK(damageNow(world, kEnemy, target) == reduced);
    }
}

// Criterion R18, and the worry "the larger of two slows counts". The factors of Tar and Slow field
// differ, so the smallest is not the largest and not the product.
TEST_CASE("slow: the smallest of a strip and a sphere counts in both orders of the array") {
    SkillWorld round(tar());
    World &world = round.world;
    sendAwayAllBut(world, {});
    const glm::vec3 spot{0.0f, 0.0f, 24.0f};
    placeOnGround(world, kEnemy, spot);
    const float normal = firstGain(world, kEnemy);
    const float strong = skills::slowField().row().amount;
    const float weak = tar().row().amount;
    REQUIRE(strong < weak);
    const Area strip =
        stripOf(tar(), spot - glm::vec3(50.0f, 0.0f, 0.0f), {200.0f, 0.0f, 0.0f}, kUser, 100);
    const Area sphere = skills::areaOf(spot, kUser, 100);
    for (const std::vector<Area> &areas :
         {std::vector<Area>{strip, sphere}, std::vector<Area>{sphere, strip}}) {
        skills::setAreas(world, areas);
        CHECK(isNear(firstGain(world, kEnemy), normal * strong, 0.01f));
    }
    skills::setAreas(world, {strip});
    CHECK(isNear(firstGain(world, kEnemy), normal * weak, 0.01f));
}
