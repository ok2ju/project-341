#include "roster.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace roster;
using namespace skills;

// The launch, the flight and the end of a projectile.

namespace {

// Where a shot of slot 0 along `cmd` is after `moves` moves, and its velocity there.
struct Flight {
    glm::vec3 origin;
    glm::vec3 velocity;
};

Flight flightOf(const Gun &gun, glm::vec3 eye, const UserCmd &cmd, int moves) {
    const glm::vec3 direction = viewForward(cmd.yaw, cmd.pitch);
    const glm::vec3 start = eye + direction * kProjectileStartDistance;
    const glm::vec3 velocity = direction * gun.row().projectileSpeed;
    const float time = static_cast<float>(moves) * kTickSeconds;
    const glm::vec3 fall = kUpward * (gun.row().gravity ? kProjectileGravity : 0.0f);
    return {start + velocity * time - fall * (0.5f * time * time), velocity - fall * time};
}

// Slot 0 in the air right under the ceiling at Z 512. The eye is about 6 units below it.
constexpr glm::vec3 kUnderCeiling{-128.0f, 0.0f, 479.5f};

// `count` projectiles in the first places. They hang in the air, far from everybody.
void fillProjectiles(World &world, std::size_t count) {
    const Projectile hanging =
        projectileOf(launcher(), kEnemy, {0.0f, -900.0f, 400.0f}, glm::vec3(0.0f));
    setProjectiles(world, std::vector<Projectile>(count, hanging));
}

} // namespace

// Criterion R15.
TEST_CASE("launch: the start and the first move and the ammunition and the refire time (table: "
          "launcher and lobber)") {
    for (const Gun &gun : splashGuns()) {
        CAPTURE(gun.name);
        GunWorld round(gun);
        World &world = round.world;
        sendAwayAllBut(world, {kUser});
        const glm::vec3 eye = shots::eyeOf(world, kUser);
        const UserCmd cmd = shots::fireAlong(30.0f, 20.0f);
        fillProjectiles(world, 1); // the new one takes the second place
        advance(world, kUser, cmd);
        CHECK(shots::eventTypes(world) == "WeaponFire");
        CHECK(int{shots::theEvent(world, EventType::WeaponFire).param} == int{gun.id()});
        REQUIRE(activeProjectiles(world) == 2);
        const Projectile &projectile = world.state().projectiles[1];
        const Flight expected = flightOf(gun, eye, cmd, 1);
        CHECK(isNearVector(projectile.origin, expected.origin));
        CHECK(isNearVector(projectile.velocity, expected.velocity));
        CHECK(projectile.ticksLeft == kProjectileTicks - 1);
        CHECK(int{projectile.owner} == kUser);
        CHECK(int{projectile.weapon} == int{gun.id()});
        CHECK(loadout::countsOf(world).signature.mag == gun.row().magazine - 1);

        // Held fire shoots again after `fireInterval` ticks and not before.
        int next = 0;
        for (int n = 1; next == 0 && n <= gun.row().fireInterval; ++n) {
            advance(world, kUser, cmd);
            next = weapons::shotCount(world) > 0 ? n : 0;
        }
        CHECK(next == gun.row().fireInterval);
    }
}

// Criterion R15: no projectile starts when something is in the first 14 units.
TEST_CASE("launch: a wall or an enemy in the first 14 units gives the impact in the same tick") {
    for (const bool isEnemy : {false, true}) {
        CAPTURE(isEnemy);
        const Gun gun = launcher();
        GunWorld round(gun);
        World &world = round.world;
        sendAwayAllBut(world, {kUser});
        if (isEnemy) { // it stands on the head of the shooter
            placeOnGround(world, kEnemy, headOf(playerOf(world, kUser)));
        } else {
            placeInAir(world, kUser, kUnderCeiling);
        }
        advance(world, kUser, shots::fireAlong(0.0f, kMaxPitch));
        CHECK(weapons::shotCount(world) == 1);
        CHECK(activeProjectiles(world) == 0);
        const GameEvent impact = shots::theEvent(world, EventType::Impact);
        CHECK(impact.pos == impact.pos2);
        CHECK(int{impact.other} == (isEnemy ? kEnemy : int{kNone}));
        const float rise = impact.pos.z - playerOf(world, kUser).origin.z - kEyeHeight;
        CHECK(rise > 0.0f);
        CHECK(rise < kProjectileStartDistance);
        CHECK((signature::damageTo(world, kEnemy) == gun.row().damage) == isEnemy);
        CHECK(signature::damageTo(world, kUser) > 0); // its own splash
        CHECK(loadout::countsOf(world).signature.mag == gun.row().magazine - 1);
        CHECK(playerOf(world, kUser).refireTimer > 0);
    }
}

// Criterion R15, and the worry "a full array still takes ammunition".
TEST_CASE("launch: with no free place nothing happens (table: a free way and a blocked start)") {
    for (const Gun &gun : splashGuns()) {
        for (const bool isBlocked : {false, true}) {
            CAPTURE(gun.name);
            CAPTURE(isBlocked);
            GunWorld round(gun);
            World &world = round.world;
            sendAwayAllBut(world, {kUser});
            const UserCmd look = viewCmd(0.0f, isBlocked ? kMaxPitch : 0.0f);
            UserCmd fire = look;
            fire.buttons = kButtonFire;
            if (isBlocked) {
                placeInAir(world, kUser, kUnderCeiling);
            }
            World free = world;
            fillProjectiles(world, world.state().projectiles.size());
            World idle = world;
            advance(world, kUser, fire);
            advance(idle, kUser, look);
            CHECK(shots::eventTypes(world) == shots::eventTypes(idle));
            CHECK(weapons::shotCount(world) == 0);
            CHECK(sameButButtons(world.state(), idle.state()));

            // One free place is enough.
            fillProjectiles(free, free.state().projectiles.size() - 1);
            advance(free, kUser, fire);
            CHECK(weapons::shotCount(free) == 1);
        }
    }
}

// Criterion R16: 60 ticks against the formula of PLAN 6.
TEST_CASE("flight: straight without gravity and an arc with it (table: launcher and lobber)") {
    for (const Gun &gun : splashGuns()) {
        CAPTURE(gun.name);
        GunWorld round(gun);
        World &world = round.world;
        sendAwayAllBut(world, {kUser});
        placeOnGround(world, kUser, {-600.0f, 0.0f, 24.0f});
        const glm::vec3 eye = shots::eyeOf(world, kUser);
        const UserCmd cmd = shots::fireAlong(10.0f, 25.0f);
        advance(world, kUser, cmd);
        BrokenTicks wrong;
        for (int moves = 1; moves <= 60; ++moves) {
            const Projectile &projectile = world.state().projectiles[0];
            const Flight expected = flightOf(gun, eye, cmd, moves);
            wrong.add(moves, projectile.ticksLeft != kProjectileTicks - moves ||
                                 !isNearVector(projectile.origin, expected.origin, 0.1f) ||
                                 !isNearVector(projectile.velocity, expected.velocity, 0.1f));
            advance(world);
        }
        CAPTURE(wrong.firstTick);
        CHECK(wrong.count == 0);
    }
}

// Criterion R16, and the worries "a projectile hits its owner or a teammate" and "skips a wall".
// The wall of the last row is thinner than one tick of flight.
TEST_CASE("flight: it passes the own team and a dead player and an enemy or a thin wall stops it "
          "(table)") {
    struct Row {
        std::string name;
        int standing; // in the middle of the way
        bool isDead;
        bool hasWall;
        bool isStopped;
    };
    const std::vector<Row> rows = {
        {"a teammate", kTeammate, false, false, false}, {"the owner", kUser, false, false, false},
        {"a dead enemy", kEnemy, true, false, false},   {"an enemy", kEnemy, false, false, true},
        {"a thin wall", kTeammate, false, true, true},
    };
    constexpr float kWallX = 30.0f;
    const std::string wall =
        movement::box({kWallX, -64.0f, 0.0f}, {kWallX + 2.0f, 64.0f, 128.0f}, "wall");
    const float speed = launcher().row().projectileSpeed;
    REQUIRE(speed * kTickSeconds > 2.0f);
    for (const Row &row : rows) {
        CAPTURE(row.name);
        GunWorld round(launcher(), arena(row.hasWall ? wall : ""));
        World &world = round.world;
        sendAwayAllBut(world, {});
        placeOnGround(world, row.standing, {0.0f, 0.0f, 24.0f});
        if (row.isDead) {
            kill(world, row.standing);
        }
        setProjectiles(
            world, {projectileOf(launcher(), kUser, {-100.0f, 0.0f, 30.0f}, {speed, 0.0f, 0.0f})});
        const int ticks = static_cast<int>(200.0f / (speed * kTickSeconds));
        int impacts = 0;
        float farthest = -100.0f;
        for (int n = 0; n < ticks; ++n) {
            advance(world);
            for (const GameEvent &event : shots::eventsOf(world, EventType::Impact)) {
                ++impacts;
                CHECK(int{event.other} == (row.hasWall ? int{kNone} : row.standing));
                CHECK(isNear(event.pos.x, row.hasWall ? kWallX : kPlayerMins.x, 0.1f));
            }
            if (activeProjectiles(world) > 0) {
                farthest = std::max(farthest, world.state().projectiles[0].origin.x);
            }
        }
        CHECK(impacts == (row.isStopped ? 1 : 0));
        CHECK(activeProjectiles(world) == (row.isStopped ? 0 : 1));
        CHECK((farthest > kWallX) == !row.isStopped);
    }
}

// Criterion R16, and the worry "a projectile never ends". The last tick still has its move, so the
// impact is two moves from the start.
TEST_CASE("flight: the last tick gives an impact with splash in the air after its move") {
    for (const Gun &gun : splashGuns()) {
        CAPTURE(gun.name);
        GunWorld round(gun);
        World &world = round.world;
        sendAwayAllBut(world, {kUser, kEnemy});
        const glm::vec3 start = kEnemySpot + glm::vec3(60.0f, 60.0f, 20.0f);
        constexpr glm::vec3 kSpeed{1000.0f, 0.0f, 0.0f}; // 8 units in a tick, away from both
        setProjectiles(world, {projectileOf(gun, kUser, start, kSpeed, 2)});
        const glm::vec3 point = start + kSpeed * (2.0f * kTickSeconds);
        advance(world);
        CHECK(shots::eventTypes(world) == "");
        CHECK(world.state().projectiles[0].ticksLeft == 1);
        advance(world);
        CHECK(shots::eventTypes(world) == "Impact Damage");
        CHECK(activeProjectiles(world) == 0);
        const GameEvent impact = shots::theEvent(world, EventType::Impact);
        CHECK(int{impact.other} == int{kNone});
        CHECK(int{impact.player} == kUser);
        CHECK(int{impact.param} == int{gun.id()});
        CHECK(isNearVector(impact.pos, point, 0.2f));
        CHECK(impact.pos2 == impact.pos);
        rounds::idle(world, 3);
        CHECK(activeProjectiles(world) == 0);
        CHECK(shots::eventsOf(world, EventType::Impact).empty());
    }
}

// Criterion R17, and the worry "splash hits the direct target twice". The middle slot is hit
// directly, and the other two stand beside it.
TEST_CASE("impact: the direct hit comes first and then the splash in slot order") {
    for (const Gun &gun : splashGuns()) {
        CAPTURE(gun.name);
        GunWorld round(gun);
        World &world = round.world;
        sendAwayAllBut(world, {kUser});
        placeOnGround(world, kUser, {-600.0f, 0.0f, 24.0f});
        placeOnGround(world, kSecondEnemy, {0.0f, 0.0f, 24.0f});
        placeOnGround(world, kEnemy, {0.0f, 50.0f, 24.0f});
        placeOnGround(world, kThirdEnemy, {0.0f, -50.0f, 24.0f});
        signature::setHealth(world, kEnemy, 1);
        setProjectiles(world, {projectileOf(gun, kUser, {-20.0f, 0.0f, 24.0f},
                                            {gun.row().projectileSpeed, 0.0f, 0.0f})});
        advance(world);
        CHECK(shots::eventTypes(world) == "Impact Damage Damage Death Damage");
        const GameEvent impact = shots::theEvent(world, EventType::Impact);
        CHECK(int{impact.other} == kSecondEnemy);
        CHECK(impact.pos == impact.pos2);
        CHECK(isNear(impact.pos.x, kPlayerMins.x, 0.1f));
        const std::vector<GameEvent> damages = shots::eventsOf(world, EventType::Damage);
        REQUIRE(damages.size() == 3U);
        CHECK(int{damages[0].player} == kSecondEnemy);
        CHECK(damages[0].amount == static_cast<float>(gun.row().damage));
        CHECK(damages[0].zone != HitZone::None);
        CHECK(int{damages[1].player} == kEnemy);
        CHECK(int{damages[2].player} == kThirdEnemy);
        for (std::size_t i = 1; i < damages.size(); ++i) {
            CHECK(damages[i].zone == HitZone::None);
            CHECK(damages[i].amount < damages[0].amount);
        }
        const GameEvent death = shots::theEvent(world, EventType::Death);
        CHECK(int{death.param} == int{gun.id()});
        CHECK(death.zone == HitZone::None);
        CHECK(playerOf(world, kUser).kills == 1);
    }
}

// Criterion R17: the multiplier of the zone, and no falloff. The head box is inside the body box,
// so the projectile is fast enough to reach both in one tick.
TEST_CASE("impact: a direct hit has the damage of its zone (table: 3 zones)") {
    for (const Gun &gun : splashGuns()) {
        for (const HitZone zone : {HitZone::Head, HitZone::Body, HitZone::Legs}) {
            CAPTURE(gun.name);
            CAPTURE(zone);
            GunWorld round(gun);
            World &world = round.world;
            sendAwayAllBut(world, {kEnemy});
            const glm::vec3 point = shots::targetPoint(world, kEnemy, zone);
            setProjectiles(world, {projectileOf(gun, kUser, point - glm::vec3(20.0f, 0.0f, 0.0f),
                                                {3000.0f, 0.0f, 0.0f})});
            advance(world);
            const GameEvent damage = shots::theEvent(world, EventType::Damage);
            CHECK(damage.zone == zone);
            CHECK(damage.amount == shots::expectedDamage(gun.row(), 1.0f, zone));
        }
    }
}

// Criterion R21, and the rule of the design that splash reaches living players only: the dead owner
// and a dead enemy lie beside the target.
TEST_CASE("owner: the projectile of a dead owner flies on and counts its kill") {
    GunWorld round(launcher());
    World &world = round.world;
    sendAwayAllBut(world, {kEnemy});
    signature::setHealth(world, kEnemy, 1);
    placeOnGround(world, kUser, {0.0f, 40.0f, 24.0f});
    placeOnGround(world, kSecondEnemy, {0.0f, -40.0f, 24.0f});
    kill(world, kUser);
    kill(world, kSecondEnemy);
    const int deaths = playerOf(world, kUser).deaths;
    setProjectiles(world, {projectileOf(launcher(), kUser, {-100.0f, 0.0f, 24.0f},
                                        {launcher().row().projectileSpeed, 0.0f, 0.0f})});
    for (int n = 0; n < 20 && playerOf(world, kEnemy).alive; ++n) {
        advance(world);
    }
    const GameEvent death = shots::theEvent(world, EventType::Death);
    CHECK(int{death.player} == kEnemy);
    CHECK(int{death.other} == kUser);
    CHECK(playerOf(world, kUser).kills == 1);
    CHECK(playerOf(world, kUser).deaths == deaths);
    CHECK(shots::eventsOf(world, EventType::Damage).size() == 1U);
    for (const int slot : {kUser, kSecondEnemy}) {
        CAPTURE(slot);
        CHECK(playerOf(world, slot).velocity == glm::vec3(0.0f));
    }
}

// Criterion R21: the phase RoundEnd.
TEST_CASE("round end: a projectile flies and has an impact but gives no damage and no push") {
    GunWorld round(launcher());
    World &world = round.world;
    rounds::winRound(world, rounds::kTeamA);
    REQUIRE(world.state().phase == MatchPhase::RoundEnd);
    rounds::setTeamAlive(world, rounds::kTeamB, true);
    stage(world);
    sendAwayAllBut(world, {kUser, kEnemy});
    World idle = world;
    setProjectiles(world, {projectileOf(launcher(), kUser, {-60.0f, 0.0f, 24.0f},
                                        {launcher().row().projectileSpeed, 0.0f, 0.0f})});
    const float before = world.state().projectiles[0].origin.x;
    advance(world);
    advance(idle);
    CHECK(world.state().projectiles[0].origin.x > before + 1.0f);
    std::size_t impacts = 0;
    std::size_t damages = 0;
    for (int n = 0; n < 10; ++n) {
        advance(world);
        advance(idle);
        impacts += shots::eventsOf(world, EventType::Impact).size();
        damages += shots::eventsOf(world, EventType::Damage).size();
    }
    REQUIRE(world.state().phase == MatchPhase::RoundEnd);
    CHECK(impacts == 1U);
    CHECK(damages == 0U);
    CHECK_FALSE(isTouched(world, idle, kEnemy));
    CHECK_FALSE(isTouched(world, idle, kUser));
}

// Criterion R21: both projectiles end in one tick, so nobody wins.
TEST_CASE("draw: two projectiles kill both teams in one tick") {
    MatchConfig config = skillConfig(launcher().character);
    config.teamSize = 1;
    const MapData map = arena();
    World world;
    shots::startPlaying(world, map, config);
    signature::setHealth(world, kUser, 1);
    signature::setHealth(world, kEnemy, 1);
    const glm::vec3 above{0.0f, 0.0f, 40.0f};
    const glm::vec3 enemy = playerOf(world, kEnemy).origin;
    const glm::vec3 user = playerOf(world, kUser).origin;
    setProjectiles(world, {projectileOf(launcher(), kUser, enemy + above, glm::vec3(0.0f), 1),
                           projectileOf(launcher(), kEnemy, user + above, glm::vec3(0.0f), 1)});
    advance(world);
    CHECK(shots::eventsOf(world, EventType::Death).size() == 2U);
    CHECK(playerOf(world, kUser).kills == 1);
    CHECK(playerOf(world, kEnemy).kills == 1);
    CHECK(world.state().phase == MatchPhase::RoundEnd);
    CHECK(world.state().lastResult == RoundResult::Draw);
    CHECK(world.state().roundsWon == rounds::Score{0, 0});
}
