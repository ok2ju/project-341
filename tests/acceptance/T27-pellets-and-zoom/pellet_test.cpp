#include <doctest/doctest.h>

#include "signature.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace rounds;
using namespace shots;
using namespace weapons;
using namespace loadout;
using namespace signature;

namespace {

// Slot 0 is Bolt with the scatter gun in hand. Every other slot has no character.
MatchConfig boltConfig(int teamSize) {
    MatchConfig config = configOf(bolt());
    config.teamSize = teamSize;
    return config;
}

// The `HitZone` values of the Damage events of the last tick, one bit each.
unsigned zonesHit(const World &world) {
    unsigned zones = 0;
    for (const GameEvent &event : eventsOf(world, EventType::Damage)) {
        zones |= 1U << static_cast<unsigned>(event.zone);
    }
    return zones;
}

constexpr unsigned bit(HitZone zone) { return 1U << static_cast<unsigned>(zone); }

} // namespace

// Criterion A1 (PLAN 8 "Kinds", "Hit zones" and "Spread"), and the worries "all pellets share one
// offset", "the wall is so near that all offsets look equal" and "all pellets take the zone of the
// first one". The aim is at the height where two zones meet. `shootAndCheck` compares each end
// point, zone and damage with the two draws and the trace of that pellet.
TEST_CASE("pellets: each pellet has its own offset and its own hit zone (table: the neck and the "
          "leg split with 40 shots each)") {
    const WeaponRow gun = scatterGun();
    const HitVolumes volumes = hitVolumes(false);
    struct Row {
        std::string name;
        float height; // of the aim, relative to the origin of the target
        unsigned bothZones;
    };
    const std::vector<Row> rows = {
        {"neck", volumes.headMins.z, bit(HitZone::Head) | bit(HitZone::Body)},
        {"leg split", volumes.legSplitZ, bit(HitZone::Body) | bit(HitZone::Legs)},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        ArmedWorld round(bolt());
        World &world = round.world;
        placeDuel(world);
        setHealth(world, kTarget, kToughHealth);
        idle(world, 1);
        const glm::vec3 aim =
            playerOf(world, kTarget).origin + glm::vec3(kPlayerMins.x, 0.0f, row.height);
        // The disc at the target is much larger than the tolerance of a point.
        const float radius = gun.spreadStill * glm::distance(eyeOf(world, kShooter), aim);
        REQUIRE(radius > 50.0f * kPointTolerance);

        int mixedShots = 0;
        for (int shot = 1; shot <= 40; ++shot) {
            CAPTURE(shot);
            readySignature(world); // the generator goes on
            shootAndCheck(world, kShooter, aim);

            CHECK(eventsOf(world, EventType::WeaponFire).size() == 1U);
            const std::vector<GameEvent> impacts = eventsOf(world, EventType::Impact);
            REQUIRE(impacts.size() == static_cast<std::size_t>(gun.pelletCount));
            int equalEnds = 0;
            for (std::size_t i = 0; i < impacts.size(); ++i) {
                for (std::size_t j = i + 1; j < impacts.size(); ++j) {
                    equalEnds += impacts[i].pos2 == impacts[j].pos2 ? 1 : 0;
                }
            }
            CHECK(equalEnds == 0);
            mixedShots += (zonesHit(world) & row.bothZones) == row.bothZones ? 1 : 0;
        }
        CHECK(mixedShots >= 10);
    }
}

// Criterion R1 (PLAN 8 "Firing" and "Recoil", ADR 8 rule 5), and the worries "a shot takes one
// round per pellet", "the recoil grows once per pellet", "the recoil of the shot moves its own
// later pellets" and "the recoil is drawn before the pellets and the base weapon changes". The
// recoil is not zero before the shot, so the pellets must follow the old one.
TEST_CASE("pellets: one shot is one round and one refire wait and one step of recoil (table: 3 "
          "weapons)") {
    struct Row {
        std::string name;
        std::uint8_t character;
        std::uint8_t hand;
    };
    const std::vector<Row> rows = {
        {"scatter gun", bolt(), kSignatureSlot},
        {"base weapon", bolt(), kBaseSlot},
        {"long rifle", mast(), kSignatureSlot},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const WeaponRow weapon = rowOf(row.character, row.hand);
        ArmedWorld round(row.character);
        World &world = round.world;
        const RecoilOffset recoil{0.5f, -0.25f};
        takeInHand(world, row.hand);
        setRecoil(world, kShooter, recoil);
        const WorldState before = world.state();
        const Counts countsBefore = countsOf(world);

        advance(world, kShooter, wallFire());
        checkEvents(world, expectedShot(world.map(), before, kShooter, wallFire(),
                                        currentSpread(before, kShooter)));

        Counts wanted = countsBefore;
        (row.hand == kBaseSlot ? wanted.base : wanted.signature).mag -= 1;
        CHECK(countsOf(world) == wanted);
        CHECK(playerOf(world, kShooter).refireTimer == weapon.fireInterval);
        CHECK(sameRng(world.state().rng, afterDraws(before.rng, 2 * weapon.pelletCount + 1)));

        // The last draw of the shot is that of the recoil.
        Pcg32 rng = afterDraws(before.rng, 2 * weapon.pelletCount);
        const float side = 2.0f * pcg32Unit(rng) - 1.0f;
        CHECK(isNearAngle(recoilOf(world).pitch,
                          std::min(recoil.pitch + weapon.recoilPitch, weapon.recoilMax)));
        CHECK(isNearAngle(recoilOf(world).yaw, std::clamp(recoil.yaw + weapon.recoilYaw * side,
                                                          -weapon.recoilMax, weapon.recoilMax)));
    }
}

// Criterion R2 (PLAN 8 "Damage steps"), and the worries "the damage is added up and rounded once",
// "the falloff uses the distance of the first pellet" and "the target dies early and the test
// counts too few hits".
TEST_CASE("pellets: each pellet has its own damage and falloff and rounding (near and shield and "
          "far and two distances)") {
    const WeaponRow gun = scatterGun();

    SUBCASE("near: all pellets on the body") {
        ArmedWorld round(bolt());
        World &world = round.world;
        placeOnGround(world, kShooter, kNearShooter);
        placeOnGround(world, kTarget, kNearTarget);
        idle(world, 1);
        const std::int32_t each = traceDamage(gun, 0.0f, HitZone::Body);
        const std::int32_t total = gun.pelletCount * each;
        REQUIRE(each == gun.damage);
        // No shield, one that ends inside the second pellet, and one that ends inside the last.
        for (const std::int32_t shield : {0, each + each / 2, total - 1}) {
            CAPTURE(shield);
            REQUIRE(shield < total);
            readySignature(world);
            setHealth(world, kTarget, kToughHealth, shield);
            shootAndCheck(world, kShooter, targetPoint(world, kTarget, HitZone::Body));
            REQUIRE(zonesHit(world) == bit(HitZone::Body));
            CHECK(eventsOf(world, EventType::Damage).size() ==
                  static_cast<std::size_t>(gun.pelletCount));
            CHECK(damageTo(world, kTarget) == total); // the events do not subtract the shield
            CHECK(playerOf(world, kTarget).shield == 0);
            CHECK(playerOf(world, kTarget).health == kToughHealth - (total - shield));
        }
    }

    SUBCASE("far: beyond falloffEnd every hit has the reduced damage") {
        ArmedWorld round(bolt());
        World &world = round.world;
        placeOnGround(world, kShooter, {-900.0f, 0.0f, 24.0f});
        placeOnGround(world, kTarget, {900.0f, 0.0f, 24.0f});
        setHealth(world, kTarget, kToughHealth);
        idle(world, 1);
        REQUIRE(1700.0f > gun.falloffEnd);
        const float reduced = expectedDamage(gun, gun.falloffMin, HitZone::Body);
        REQUIRE(reduced < static_cast<float>(gun.damage));
        std::size_t hits = 0;
        std::int32_t lost = 0;
        for (int shot = 1; shot <= 100; ++shot) {
            CAPTURE(shot);
            readySignature(world);
            shootAndCheck(world, kShooter, targetPoint(world, kTarget, HitZone::Body));
            for (const GameEvent &event : eventsOf(world, EventType::Damage)) {
                CHECK(event.amount == expectedDamage(gun, gun.falloffMin, event.zone));
                ++hits;
            }
            lost += damageTo(world, kTarget);
        }
        CHECK(hits > 10U);
        CHECK(playerOf(world, kTarget).health == kToughHealth - lost);
    }

    SUBCASE("one shot hits two enemies at two distances") {
        const MapData map = arena();
        World world;
        startPlaying(world, map, boltConfig(2));
        // The two enemies stand on both sides of the aim. The box of the near one covers the left
        // half of the disc, and the box of the far one stands right of it.
        const float nearX = gun.falloffStart + 50.0f;
        const float farX = gun.falloffStart + 250.0f;
        REQUIRE(farX < gun.falloffEnd);
        placeOnGround(world, kShooter, {0.0f, 0.0f, 24.0f});
        placeOnGround(world, kTeammate, {-600.0f, 600.0f, 24.0f});
        placeOnGround(world, kTarget, {nearX, 16.0f, 24.0f});
        placeOnGround(world, kSecondEnemy, {farX, -16.0f, 24.0f});
        setHealth(world, kTarget, kToughHealth);
        setHealth(world, kSecondEnemy, kToughHealth);
        idle(world, 1);
        REQUIRE(traceDamage(gun, nearX, HitZone::Body) != traceDamage(gun, farX, HitZone::Body));
        int bothHit = 0;
        for (int shot = 1; shot <= 20; ++shot) {
            CAPTURE(shot);
            readySignature(world);
            shootAndCheck(world, kShooter, {farX, 0.0f, 28.0f});
            bothHit += damageTo(world, kTarget) > 0 && damageTo(world, kSecondEnemy) > 0 ? 1 : 0;
        }
        CHECK(bothHit >= 5);
    }
}

// Criterion R3 (night choice 6), and the worries "a victim dies twice in one shot or gives two
// kills", "a pellet stops at a player that the same shot killed" and "a pellet hits a teammate".
// The teammate stands in front of the victim and the second enemy behind it, all on one line.
TEST_CASE("pellets: a victim dies once and the later pellets pass through it (table: death at "
          "pellet 1 and at pellet 3)") {
    const WeaponRow gun = scatterGun();
    REQUIRE(gun.pelletCount > 3);
    const std::int32_t each = traceDamage(gun, 0.0f, HitZone::Body);
    for (const std::int32_t health : {1, 2 * each + 1}) {
        CAPTURE(health);
        const MapData map = arena();
        World world;
        startPlaying(world, map, boltConfig(2));
        placeOnGround(world, kShooter, {-80.0f, 0.0f, 24.0f});
        placeOnGround(world, kTeammate, {-40.0f, 0.0f, 24.0f});
        placeOnGround(world, kTarget, {0.0f, 0.0f, 24.0f});
        placeOnGround(world, kSecondEnemy, {40.0f, 0.0f, 24.0f});
        readySignature(world);
        setHealth(world, kTarget, health);
        setHealth(world, kSecondEnemy, kToughHealth);
        idle(world, 1);
        const PlayerState teammate = playerOf(world, kTeammate);

        shootAndCheck(world, kShooter, targetPoint(world, kTarget, HitZone::Body));

        const GameEvent death = theEvent(world, EventType::Death);
        CHECK(int{death.player} == kTarget);
        CHECK_FALSE(playerOf(world, kTarget).alive);
        CHECK(playerOf(world, kTarget).health == 0);
        CHECK(counts(world) == shots::countsOf(kShooter, 1, kTarget, 1));

        std::size_t victimHits = 0;
        std::size_t laterHits = 0;
        for (const GameEvent &event : eventsOf(world, EventType::Damage)) {
            victimHits += event.player == kTarget ? 1U : 0U;
            laterHits += event.player == kSecondEnemy ? 1U : 0U;
        }
        CHECK(victimHits == (health == 1 ? 1U : 3U));
        CHECK(laterHits > 0U);
        CHECK(playerOf(world, kSecondEnemy).health == kToughHealth - damageTo(world, kSecondEnemy));
        CHECK(sameBytes(playerOf(world, kTeammate), teammate));
    }
}

// Criterion R4 (PLAN 8 "Spread"), and the worry "the wall is so near that all offsets look equal".
// The wall is 512 units away, at right angles to the view.
TEST_CASE("pellets: they fill the disc of currentSpread (table: at rest and moving and airborne "
          "with 40 shots each)") {
    const WeaponRow gun = scatterGun();
    struct Row {
        std::string name;
        float height; // of the origin
        bool grounded;
        float speed; // along the wall
        float added; // to spreadStill, at least
    };
    const std::vector<Row> rows = {
        {"at rest", 24.0f, true, 0.0f, 0.0f},
        {"moving", 24.0f, true, kSpreadSpeedMax, gun.spreadMove * 0.9f},
        {"airborne", 174.0f, false, 0.0f, gun.spreadAir * 0.9f},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        ArmedWorld round(bolt());
        World &world = round.world;
        UserCmd cmd = wallFire();
        cmd.right = row.speed > 0.0f ? 1.0f : 0.0f; // with yaw 180 the right side is +Y

        float radius = 0.0f;
        float farthest = 0.0f;
        glm::vec2 low{0.0f};
        glm::vec2 high{0.0f};
        BrokenTicks outside;
        for (int shot = 1; shot <= 40; ++shot) {
            readySignature(world);
            place(world, kShooter, {-512.0f, 0.0f, row.height}, row.grounded);
            editPlayer(world, kShooter,
                       [&row](PlayerState &player) { player.velocity.y = row.speed; });
            advance(world, kShooter, cmd);
            const float spread = currentSpread(world.state(), kShooter);
            REQUIRE(spread >= gun.spreadStill + row.added - kSpreadTolerance);
            const std::vector<GameEvent> impacts = eventsOf(world, EventType::Impact);
            REQUIRE(impacts.size() == static_cast<std::size_t>(gun.pelletCount));
            for (const GameEvent &impact : impacts) {
                radius = spread * std::abs(impact.pos2.x - impact.pos.x);
                const glm::vec2 offset(impact.pos2.y - impact.pos.y, impact.pos2.z - impact.pos.z);
                outside.add(shot, glm::length(offset) > radius + kPointTolerance);
                farthest = std::max(farthest, glm::length(offset));
                low = glm::min(low, offset);
                high = glm::max(high, offset);
            }
        }
        CAPTURE(radius);
        CAPTURE(outside.firstTick); // a shot of the row
        CHECK(outside.count == 0);
        // 320 pellets come close to the edge, so the disc is not that of a smaller spread.
        CHECK(farthest > radius * 0.95f);
        for (const int axis : {0, 1}) {
            CAPTURE(axis);
            CHECK(high[axis] > radius * 0.8f);
            CHECK(low[axis] < -radius * 0.8f);
        }
    }
}

// Criterion R5 (ADR 6.1), and the worry "the events of a heavy tick are dropped". Five pairs stand
// face to face, and each player aims at the body in front of it.
TEST_CASE("pellets: a tick in which ten scatter guns hit with every pellet keeps all events") {
    const WeaponRow gun = scatterGun();
    const auto pellets = static_cast<std::size_t>(gun.pelletCount);
    const auto playerCount = static_cast<std::size_t>(kMaxPlayers);
    MatchConfig config = neutralMatchConfig();
    config.teamSize = kMaxTeamSize;
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        config.characters[slot] = bolt();
    }
    const MapData map = movement::spawnCountMap(kMaxTeamSize, kMaxTeamSize);
    World world;
    startPlaying(world, map, config);
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        const bool isTeamA = teamOf(slot) == kTeamA;
        const float y = -512.0f + 256.0f * static_cast<float>(slot % kMaxTeamSize);
        const glm::vec3 spot = isTeamA ? kNearShooter : kNearTarget;
        placeOnGround(world, slot, {spot.x, y, spot.z});
        readySignature(world, kNoZoom, slot);
        setHealth(world, slot, kToughHealth);
    }
    idle(world, 1);

    Commands cmds{};
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        const int enemy = (slot + kMaxTeamSize) % kMaxPlayers;
        cmds[static_cast<std::size_t>(slot)] =
            shotCmd(world, slot, targetPoint(world, enemy, HitZone::Body));
    }
    world.tick(cmds);

    CHECK(eventsOf(world, EventType::WeaponFire).size() == playerCount);
    CHECK(eventsOf(world, EventType::Impact).size() == playerCount * pellets);
    CHECK(eventsOf(world, EventType::Damage).size() == playerCount * pellets);
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        CAPTURE(slot);
        CHECK(eventCount(world, EventType::WeaponFire, slot) == 1);
        CHECK(eventCount(world, EventType::Impact, slot) == gun.pelletCount);
        CHECK(playerOf(world, slot).health == kToughHealth - gun.pelletCount * gun.damage);
    }
}
