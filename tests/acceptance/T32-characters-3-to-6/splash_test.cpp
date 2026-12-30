#include "roster.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace roster;
using namespace skills;

// Splash, knockback and own splash. A projectile with no speed and one tick left ends at a chosen
// point.

namespace {

// The corners of the box of `slot` that a ray from `point` reaches, and whether it reaches the
// origin.
struct Seen {
    int corners = 0;
    bool origin = false;
};

Seen seenFrom(const World &world, int slot, glm::vec3 point) {
    const auto isFree = [&](glm::vec3 to) {
        return traceBox(world.map(), point, to, glm::vec3(0.0f), glm::vec3(0.0f)).fraction == 1.0f;
    };
    const PlayerState &player = playerOf(world, slot);
    const glm::vec3 mins = boxMins(player);
    const glm::vec3 maxs = boxMaxs(player);
    Seen seen{.origin = isFree(player.origin)};
    for (const float x : {mins.x, maxs.x}) {
        for (const float y : {mins.y, maxs.y}) {
            for (const float z : {mins.z, maxs.z}) {
                seen.corners += isFree({x, y, z}) ? 1 : 0;
            }
        }
    }
    return seen;
}

glm::vec3 raisedOrigin(const World &world, int slot) {
    return playerOf(world, slot).origin + kKnockbackRaise;
}

// The push of `damage` along the unit vector `direction`.
glm::vec3 pushOf(const Gun &gun, glm::vec3 direction, float damage) {
    return direction * gun.row().knockback * damage;
}

// The smallest distance at which `splashDamage` gives 1.
float distanceOfOne(const WeaponRow &row) {
    for (float distance = 0.0f; distance <= row.splashRadius; distance += 0.25f) {
        if (splashDamage(row, distance) == 1) {
            return distance;
        }
    }
    FAIL("no distance gives 1 damage");
    return 0.0f;
}

} // namespace

// Criterion R18: damage step 1.
TEST_CASE("splash damage: it falls in a line to 0 at the radius (table)") {
    for (const Gun &gun : splashGuns()) {
        CAPTURE(gun.name);
        const WeaponRow row = gun.row();
        REQUIRE(row.splashRadius > 0.0f);
        const auto damage = static_cast<float>(row.damage);
        CHECK(splashDamage(row, 0.0f) == row.damage);
        CHECK(splashDamage(row, row.splashRadius * 0.25f) ==
              static_cast<std::int32_t>(std::floor(damage * 0.75f)));
        CHECK(splashDamage(row, row.splashRadius * 0.5f) ==
              static_cast<std::int32_t>(std::floor(damage * 0.5f)));
        CHECK(splashDamage(row, row.splashRadius) == 0);
    }
}

// Criterion R18: the distance runs to the nearest point of the box. Criterion R19: the push runs to
// the raised origin with the damage of step 1. A teammate of the owner stands near too.
TEST_CASE("splash: the nearest point of the box gives the damage and the raised origin the push "
          "(table: 5 points)") {
    struct Row {
        std::string name;
        glm::vec3 offset; // from the origin of the enemy
    };
    const std::vector<Row> rows = {
        {"in front of a face", {-60.0f, 5.0f, 10.0f}}, {"beside an edge", {50.0f, 50.0f, 0.0f}},
        {"off a corner", {-50.0f, -45.0f, 70.0f}},     {"above", {4.0f, 0.0f, 90.0f}},
        {"at the feet", {-30.0f, 0.0f, -20.0f}},
    };
    for (const Gun &gun : splashGuns()) {
        for (const Row &row : rows) {
            CAPTURE(gun.name);
            CAPTURE(row.name);
            GunWorld round(gun);
            World &world = round.world;
            sendAwayAllBut(world, {kEnemy});
            placeOnGround(world, kTeammate, kEnemySpot + glm::vec3(0.0f, 80.0f, 0.0f));
            World idle = world;
            advance(idle);
            explodeAt(world, gun, kUser, kEnemySpot + row.offset);
            const glm::vec3 point = shots::theEvent(world, EventType::Impact).pos;
            const glm::vec3 nearest = nearestOnBox(playerOf(world, kEnemy), point);
            const std::int32_t damage = splashDamage(gun.row(), glm::distance(point, nearest));
            REQUIRE(damage > 0);
            const glm::vec3 mate = nearestOnBox(playerOf(world, kTeammate), point);
            REQUIRE(glm::distance(point, mate) < gun.row().splashRadius);

            const GameEvent event = shots::theEvent(world, EventType::Damage);
            CHECK(int{event.player} == kEnemy);
            CHECK(int{event.other} == kUser);
            CHECK(event.amount == static_cast<float>(damage));
            CHECK(event.zone == HitZone::None);
            CHECK(isNearVector(event.pos, nearest));
            const glm::vec3 direction = glm::normalize(raisedOrigin(world, kEnemy) - point);
            CHECK(isNearVector(gainOf(world, idle, kEnemy),
                               pushOf(gun, direction, static_cast<float>(damage)), 0.2f));
            CHECK_FALSE(isTouched(world, idle, kTeammate));
        }
    }
}

// Criterion R18: the origin counts too. A small hole in the wall shows the origin and no corner.
TEST_CASE("splash: a visible origin is enough when every corner is hidden") {
    const std::string wall = movement::box({0.0f, -64.0f, 0.0f}, {16.0f, -4.0f, 128.0f}, "wall") +
                             movement::box({0.0f, 4.0f, 0.0f}, {16.0f, 64.0f, 128.0f}, "wall") +
                             movement::box({0.0f, -4.0f, 0.0f}, {16.0f, 4.0f, 20.0f}, "wall") +
                             movement::box({0.0f, -4.0f, 28.0f}, {16.0f, 4.0f, 128.0f}, "wall");
    GunWorld round(launcher(), arena(wall));
    World &world = round.world;
    sendAwayAllBut(world, {});
    placeOnGround(world, kEnemy, {33.0f, 0.0f, 24.0f});
    const glm::vec3 point{-30.0f, 0.0f, 24.0f};
    const Seen seen = seenFrom(world, kEnemy, point);
    REQUIRE(seen.corners == 0);
    REQUIRE(seen.origin);
    explodeAt(world, launcher(), kUser, point);
    CHECK(shots::eventsOf(world, EventType::Impact).size() == 1U);
    CHECK(signature::damageTo(world, kEnemy) > 0);
}

// Criterion R18, and the worry "splash goes through walls". The wall ends at Y 64, and a ledge in
// front of it hides the low corners.
TEST_CASE("splash: a wall that hides the origin and all corners stops it and one visible corner "
          "does not (table)") {
    struct Row {
        std::string name;
        float enemyY;
        int corners; // that the point sees
    };
    const std::vector<Row> rows = {{"hidden", 20.0f, 0}, {"one corner", 54.0f, 1}};
    const std::string wall = movement::box({0.0f, -64.0f, 0.0f}, {16.0f, 64.0f, 128.0f}, "wall") +
                             movement::box({-20.0f, -64.0f, 0.0f}, {-10.0f, 128.0f, 8.0f}, "wall");
    for (const Row &row : rows) {
        CAPTURE(row.name);
        GunWorld round(launcher(), arena(wall));
        World &world = round.world;
        sendAwayAllBut(world, {});
        placeOnGround(world, kEnemy, {33.0f, row.enemyY, 24.0f});
        const glm::vec3 point{-30.0f, 60.0f, 10.0f};
        const Seen seen = seenFrom(world, kEnemy, point);
        REQUIRE(seen.corners == row.corners);
        REQUIRE_FALSE(seen.origin);
        World idle = world;
        advance(idle);
        explodeAt(world, launcher(), kUser, point);
        CHECK(shots::eventsOf(world, EventType::Impact).size() == 1U);
        CHECK(isTouched(world, idle, kEnemy) == (row.corners > 0));
        CHECK((signature::damageTo(world, kEnemy) > 0) == (row.corners > 0));
    }
}

// Criterion R19: a direct hit pushes along the way of the projectile.
TEST_CASE("knockback: a direct hit pushes along the flight with the full damage") {
    GunWorld round(launcher());
    World &world = round.world;
    sendAwayAllBut(world, {kEnemy});
    World idle = world;
    const glm::vec3 way = glm::normalize(glm::vec3(3.0f, 1.0f, -1.0f));
    const glm::vec3 body = shots::targetPoint(world, kEnemy, HitZone::Body);
    setProjectiles(world, {projectileOf(launcher(), kUser, body - way * 30.0f,
                                        way * launcher().row().projectileSpeed)});
    for (int n = 0; n < 5 && shots::eventsOf(world, EventType::Damage).empty(); ++n) {
        advance(world);
        advance(idle);
    }
    const float damage = shots::theEvent(world, EventType::Damage).amount;
    CHECK(damage == static_cast<float>(launcher().row().damage));
    CHECK(isNearVector(gainOf(world, idle, kEnemy), pushOf(launcher(), way, damage), 0.2f));
}

// Criteria R12, R19 and R20: the damage is halved and then reduced, and the push is the full one.
TEST_CASE("own splash: half of the damage and then the reduction with the full push (table)") {
    constexpr std::int32_t kShield = 5;
    for (const Gun &gun : splashGuns()) {
        for (const bool isReduced : {false, true}) {
            CAPTURE(gun.name);
            CAPTURE(isReduced);
            GunWorld round(gun);
            World &world = round.world;
            sendAwayAllBut(world, {kUser});
            shots::editPlayer(world, kUser, [isReduced](PlayerState &player) {
                player.shield = kShield;
                player.shieldEffect = effectOf(cover(), 100);
                player.reductionEffect = isReduced ? effectOf(brace(), 100) : TimedEffect{};
            });
            World idle = world;
            advance(idle);
            explodeAt(world, gun, kUser, kUserSpot + glm::vec3(-40.0f, 0.0f, -10.0f));
            const glm::vec3 point = shots::theEvent(world, EventType::Impact).pos;
            const glm::vec3 nearest = nearestOnBox(playerOf(world, kUser), point);
            const std::int32_t full = splashDamage(gun.row(), glm::distance(point, nearest));
            const float rest = isReduced ? 1.0f - brace().row().amount : 1.0f;
            const auto damage =
                static_cast<std::int32_t>(std::floor(static_cast<float>(full / 2) * rest));
            REQUIRE(damage > kShield);
            const GameEvent event = shots::theEvent(world, EventType::Damage);
            CHECK(int{event.player} == kUser);
            CHECK(int{event.other} == kUser);
            CHECK(event.amount == static_cast<float>(damage));
            CHECK(playerOf(world, kUser).shield == 0);
            CHECK(playerOf(world, kUser).health == kFullHealth + kShield - damage);
            const glm::vec3 direction = glm::normalize(raisedOrigin(world, kUser) - point);
            CHECK(isNearVector(gainOf(world, idle, kUser),
                               pushOf(gun, direction, static_cast<float>(full)), 0.2f));
        }
    }
}

// Criterion R19: at the raised origin itself no direction is left (decision 505). The owner does
// not stop its own projectile, so the point can be inside its box.
TEST_CASE("knockback: with no direction it goes straight up") {
    GunWorld round(launcher());
    World &world = round.world;
    sendAwayAllBut(world, {kUser});
    World idle = world;
    advance(idle);
    explodeAt(world, launcher(), kUser, playerOf(world, kUser).origin + kKnockbackRaise);
    CHECK(isNearVector(gainOf(world, idle, kUser),
                       pushOf(launcher(), kUpward, static_cast<float>(launcher().row().damage)),
                       0.2f));
}

// Criterion R19: 1 damage of own splash is 0 after the half.
TEST_CASE("knockback: it stays when the damage rounds to 0 and then there is no Damage event") {
    GunWorld round(launcher());
    World &world = round.world;
    sendAwayAllBut(world, {kUser});
    World idle = world;
    advance(idle);
    const float east = boxMaxs(playerOf(world, kUser)).x;
    explodeAt(world, launcher(), kUser,
              {east + distanceOfOne(launcher().row()), kUserSpot.y, kUserSpot.z});
    CHECK(shots::eventTypes(world) == "Impact");
    CHECK(playerOf(world, kUser).health == kFullHealth);
    CHECK(isNear(glm::length(gainOf(world, idle, kUser)), launcher().row().knockback, 0.05f));
}

// Criterion R20, and the worry "own splash gives a kill".
TEST_CASE("own splash: a death by it counts one death and no kill") {
    GunWorld round(lobber());
    World &world = round.world;
    sendAwayAllBut(world, {kUser});
    signature::setHealth(world, kUser, 1);
    explodeAt(world, lobber(), kUser, kUserSpot - glm::vec3(0.0f, 0.0f, 20.0f));
    const GameEvent death = shots::theEvent(world, EventType::Death);
    CHECK(int{death.player} == kUser);
    CHECK(int{death.other} == kUser);
    CHECK(int{death.param} == int{lobber().id()});
    CHECK(death.zone == HitZone::None);
    CHECK(shots::counts(world) == shots::countsOf(kUser, 0, kUser, 1));
}
