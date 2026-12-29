#include "skills.h"

#include <cmath>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace skills;

// Shove is `Cone` and `Knockback`. "Tick T" is the tick of a use. A pushed player in the air has
// after tick T the velocity of the knockback less one tick of gravity.

namespace {

// The user of most cases hangs in the air, so an enemy fits below its view too.
constexpr glm::vec3 kUserAir{-600.0f, 0.0f, 200.0f};

// What an enemy at `enemy` gains from a user at `user`.
glm::vec3 knockback(glm::vec3 user, glm::vec3 enemy) {
    return glm::normalize(enemy + kKnockbackRaise - user) * shove().row().amount;
}

// The velocity of `slot` after tick T without the gravity of the tick.
glm::vec3 pushOf(const World &world, int slot) {
    return playerOf(world, slot).velocity + glm::vec3(0.0f, 0.0f, gravityStep(world));
}

} // namespace

// Criterion A2e, and the worries "the cone uses the full angle and not the angle to each side",
// "the cone measures from the origin and not from the eye", "the direction of the knockback misses
// the raise of 24" and "the direction is that of the view". The rows near an edge lie on the other
// side of it when they are measured from the origin.
TEST_CASE(
    "shove: an enemy in the cone gets the exact velocity and no other one gets any (table: 13 "
    "places)") {
    const float range = shove().row().range;
    const float angle = shove().row().angle;
    struct Row {
        std::string name;
        float yaw; // from the eye of the user, whose view is level along +X
        float pitch;
        float distance;
        bool isPushed;
        bool alive = true;
    };
    const std::vector<Row> rows = {
        {"in the middle", 0.0f, 0.0f, 200.0f, true},
        {"beside the view", 0.5f * angle, -0.25f * angle, 150.0f, true},
        {"inside the angle to the left", angle - 1.0f, 0.0f, 100.0f, true},
        {"outside the angle to the left", angle + 1.0f, 0.0f, 100.0f, false},
        {"inside the angle to the right", 1.0f - angle, 0.0f, 100.0f, true},
        {"outside the angle to the right", -1.0f - angle, 0.0f, 100.0f, false},
        {"inside the angle above", 0.0f, angle - 1.0f, 100.0f, true},
        {"outside the angle below", 0.0f, -1.0f - angle, 100.0f, false},
        {"inside the range", 0.0f, 0.3f * angle, range - 1.0f, true},
        {"beyond the range", 0.0f, -0.3f * angle, range + 1.0f, false},
        {"behind the user", 180.0f, 0.0f, 100.0f, false},
        {"dead", 0.0f, 0.0f, 200.0f, false, false},
        {"above the user", 0.0f, 89.0f, 100.0f, false},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        SkillWorld round(shove());
        World &world = round.world;
        placeInAir(world, kUser, kUserAir);
        const glm::vec3 enemy = along(shots::eyeOf(world, kUser), row.yaw, row.pitch, row.distance);
        placeInAir(world, kEnemy, enemy);
        if (!row.alive) {
            kill(world, kEnemy);
        }
        if (!row.isPushed) {
            checkNoUse(world, shove());
            continue;
        }
        useSkill(world, shove());
        CHECK(cooldownOf(world, shove()) == shove().row().cooldownTicks);
        INFO("velocity ", text(playerOf(world, kEnemy)));
        CHECK(glm::distance(pushOf(world, kEnemy), knockback(kUserAir, enemy)) <= 0.02f);
    }
}

// Criterion A2e, and the worry "Shove goes through a wall". The line of sight runs from the eye of
// the user to the origin of the enemy (PLAN 14). The places are the same in every row.
TEST_CASE("shove: a wall between the eye and the origin of the enemy blocks it (table: 4 maps)") {
    struct Row {
        std::string name;
        MapData map;
        bool isSeen;
    };
    const std::vector<Row> rows = {
        {"no wall", arena(), true},
        {"a high wall", wallArena(), false},
        {"a low wall near the user", lowWallArena(kLowWallNearUser), true},
        {"a low wall near the enemy", lowWallArena(kLowWallNearTarget), false},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        SkillWorld round(skillConfig(mast()), row.map);
        World &world = round.world;
        placeOnGround(world, kTeammate, {500.0f, 500.0f, 24.0f}); // out of the way
        placeOnGround(world, kEnemy, kTeammateSpot);
        if (row.isSeen) {
            useSkill(world, shove());
        } else {
            checkNoUse(world, shove());
        }
    }
}

// Criteria A2e and A4, and the worries "Shove hits only the first enemy" and "Shove hits a dead
// enemy or a teammate". Two enemies stand in one line and a teammate stands beside them, inside the
// cone.
TEST_CASE("shove: every enemy in the cone gets its own push and the teammates and the user get "
          "none") {
    const float angle = shove().row().angle;
    SkillWorld round(shove());
    World &world = round.world;
    placeInAir(world, kUser, kUserAir);
    const glm::vec3 eye = shots::eyeOf(world, kUser);
    const glm::vec3 first = along(eye, 0.0f, 0.0f, 100.0f);
    const glm::vec3 second = along(eye, 0.0f, 0.0f, 200.0f);
    const glm::vec3 third = along(eye, 0.5f * angle, 0.2f * angle, 250.0f);
    placeInAir(world, kEnemy, first);
    placeInAir(world, kSecondEnemy, second);
    placeInAir(world, kThirdEnemy, third);
    placeInAir(world, kTeammate, along(eye, -0.6f * angle, 0.0f, 150.0f));
    World idle = world;
    useSkill(world, shove());
    advance(idle);
    CHECK(glm::distance(pushOf(world, kEnemy), knockback(kUserAir, first)) <= 0.02f);
    CHECK(glm::distance(pushOf(world, kSecondEnemy), knockback(kUserAir, second)) <= 0.02f);
    CHECK(glm::distance(pushOf(world, kThirdEnemy), knockback(kUserAir, third)) <= 0.02f);
    for (const int slot : {kUser, kTeammate, kSecondTeammate}) {
        CAPTURE(slot);
        CHECK(hasSameMotion(playerOf(world, slot), playerOf(idle, slot)));
    }
}

// Criteria A2e and A4: for a user of team B the enemies are the players of team A. Slot 0 has moved
// before the push, so the direction runs to its origin after the tick.
TEST_CASE("shove: a user of team B pushes a player of team A and no teammate") {
    constexpr int kUserB = kEnemy;
    SkillWorld round(skillConfig(kNone, mast()));
    World &world = round.world;
    placeInAir(world, kUserB, kUserAir);
    const glm::vec3 eye = shots::eyeOf(world, kUserB);
    placeInAir(world, kUser, along(eye, 0.0f, 0.0f, 100.0f));
    placeInAir(world, kSecondEnemy, along(eye, -0.6f * shove().row().angle, 0.0f, 150.0f));
    World idle = world;
    useSkill(world, shove(), {}, kUserB);
    advance(idle);
    CHECK(cooldownOf(world, shove(), kUserB) == shove().row().cooldownTicks);
    CHECK(glm::distance(pushOf(world, kUser), knockback(kUserAir, playerOf(world, kUser).origin)) <=
          0.02f);
    CHECK(hasSameMotion(playerOf(world, kSecondEnemy), playerOf(idle, kSecondEnemy)));
}

// Criterion A2e: the push adds to the velocity of the enemy.
TEST_CASE("shove: the push adds to the velocity that the enemy has") {
    const glm::vec3 velocity{-120.0f, 90.0f, 40.0f};
    SkillWorld round(shove());
    World &world = round.world;
    placeInAir(world, kUser, kUserAir);
    const glm::vec3 enemy = along(shots::eyeOf(world, kUser), 0.0f, 0.0f, 200.0f);
    placeInAir(world, kEnemy, enemy);
    shots::editPlayer(world, kEnemy,
                      [velocity](PlayerState &player) { player.velocity = velocity; });
    useSkill(world, shove());
    CHECK(glm::distance(pushOf(world, kEnemy), velocity + knockback(kUserAir, enemy)) <= 0.02f);
}

// Criterion R12, and the worry "a zero direction gives NaN". The raised origin of the enemy is the
// origin of the user.
TEST_CASE("shove: with no direction the push is straight up") {
    SkillWorld round(shove());
    World &world = round.world;
    placeInAir(world, kUser, kUserAir);
    placeInAir(world, kEnemy, kUserAir - kKnockbackRaise);
    useSkill(world, shove(), viewCmd(0.0f, -kMaxPitch));
    INFO("velocity ", text(playerOf(world, kEnemy)));
    CHECK(glm::distance(pushOf(world, kEnemy), {0.0f, 0.0f, shove().row().amount}) <= 0.02f);
    CHECK(isValid(world));
}

// Criterion A3 (decision 157), and the worries "a pushed enemy enters another player or a wall" and
// "the pushed enemy moves the player that it hits". The blocker is a teammate of the user or an
// enemy beyond the range, and it moves before or after the pushed enemy.
TEST_CASE("shove: a pushed enemy stops at the box of another player (table: a teammate and an "
          "enemy)") {
    const float range = shove().row().range;
    for (const int blocker : {kTeammate, kSecondEnemy}) {
        CAPTURE(blocker);
        SkillWorld round(shove());
        World &world = round.world;
        const glm::vec3 wall = kUserSpot + glm::vec3(range + 10.0f, 0.0f, 0.0f);
        placeOnGround(world, kTeammate, {-900.0f, -600.0f, 24.0f});
        placeOnGround(world, blocker, wall);
        placeOnGround(world, kEnemy, wall - glm::vec3(80.0f, 0.0f, 0.0f));
        const PlayerState still = playerOf(world, blocker);
        const float start = playerOf(world, kEnemy).origin.x;
        BrokenTicks overlapping;
        BrokenTicks moved;
        for (int n = 0; n <= 150; ++n) { // tick T + n
            if (n == 0) {
                useSkill(world, shove());
            } else {
                advance(world);
            }
            overlapping.add(n, overlapCount(world) > 0);
            moved.add(n, !hasSameMotion(playerOf(world, blocker), still));
        }
        const PlayerState &pushed = playerOf(world, kEnemy);
        INFO("pushed ", text(pushed));
        CHECK(pushed.origin.x > start + 40.0f);
        CHECK(gapX(pushed, playerOf(world, blocker)) > 0.0f);
        CHECK(gapX(pushed, playerOf(world, blocker)) < 1.0f);
        CAPTURE(overlapping.firstTick);
        CHECK(overlapping.count == 0);
        CAPTURE(moved.firstTick);
        CHECK(moved.count == 0);
    }
}

// Criterion R13, and the worry "a pushed enemy enters another player or a wall".
TEST_CASE("shove: a pushed enemy stops at a wall") {
    constexpr float kWall = 1024.0f; // the east wall of the room
    SkillWorld round(shove());
    World &world = round.world;
    placeOnGround(world, kEnemy, {kWall - 80.0f, 0.0f, 24.0f});
    placeOnGround(world, kUser, {kWall - 200.0f, 0.0f, 24.0f});
    useSkill(world, shove());
    BrokenTicks invalid;
    for (int n = 1; n <= 150; ++n) {
        advance(world);
        invalid.add(n, !isValid(world) || boxMaxs(playerOf(world, kEnemy)).x > kWall);
    }
    CAPTURE(invalid.firstTick);
    CHECK(invalid.count == 0);
    CHECK(boxMaxs(playerOf(world, kEnemy)).x > kWall - 1.0f);
}
