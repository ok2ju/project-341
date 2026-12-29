#include <doctest/doctest.h>

#include "loadout.h"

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

namespace {

// 96 units apart. The spread of the long rifle moves a shot by about 2 units here, so a shot at the
// centre of the body hits the body.
constexpr glm::vec3 kNearShooter{-48.0f, 0.0f, 24.0f};
constexpr glm::vec3 kNearTarget{48.0f, 0.0f, 24.0f};

void placeNear(World &world) {
    placeOnGround(world, kShooter, kNearShooter);
    placeOnGround(world, kTarget, kNearTarget);
}

} // namespace

// Criterion R5 (PLAN 8 "Firing", "Damage steps" and "Recoil"), and the worries "a shot of the rifle
// takes from the magazine of slot 1", "the recoil recovers with the row of the base weapon" and
// "the kill feed event names the base weapon after a rifle kill". The long rifle has one trace per
// shot.
TEST_CASE("signature weapon: a shot of the long rifle follows the row of the rifle") {
    const WeaponRow rifle = rowOf(mast(), kSignatureSlot);
    const WeaponRow base = baseRow();
    const std::uint8_t rifleId = weaponOf(mast(), kSignatureSlot);
    REQUIRE(int{rifleId} != int{kBaseWeapon});
    REQUIRE(rifle.damage > base.damage);
    REQUIRE(rifle.fireInterval != base.fireInterval);
    REQUIRE(std::abs(rifle.recoilPitch - base.recoilPitch) > 4.0f * kAngleTolerance);
    REQUIRE(std::abs(recoverStep(rifle) - recoverStep(base)) > 4.0f * kAngleTolerance);
    ArmedWorld round(mast());
    World &world = round.world;
    placeNear(world);
    takeInHand(world, kSignatureSlot);
    REQUIRE(playerOf(world, kTarget).health == kFullHealth);

    SUBCASE("the damage, the timers, the magazine and the recoil") {
        shootAt(world, kShooter, targetPoint(world, kTarget, HitZone::Body));

        REQUIRE(eventTypes(world) == "WeaponFire Impact Damage");
        const GameEvent damage = theEvent(world, EventType::Damage);
        REQUIRE(damage.zone == HitZone::Body);
        const float distance = glm::distance(eyeOf(world, kShooter), damage.pos);
        const std::int32_t expected = traceDamage(rifle, distance, HitZone::Body);
        CHECK(damage.amount == static_cast<float>(expected));
        CHECK(playerOf(world, kTarget).health == kFullHealth - expected);
        CHECK(firedWeapon(world) == int{rifleId});
        CHECK(int{theEvent(world, EventType::Impact).param} == int{rifleId});
        CHECK(playerOf(world, kShooter).refireTimer == rifle.fireInterval);
        CHECK(countsOf(world) == Counts{fullAmmo(base), {rifle.magazine - 1, rifle.reserve}});
        CHECK(isNearAngle(recoilOf(world).pitch, std::min(rifle.recoilPitch, rifle.recoilMax)));
    }

    SUBCASE("the recovery of the recoil") {
        setRecoil(world, kShooter, {2.0f, -2.0f});
        idle(world, 5);
        CHECK(isNearAngle(recoilOf(world).pitch, 2.0f - (5.0f * recoverStep(rifle))));
        CHECK(isNearAngle(recoilOf(world).yaw, -2.0f + (5.0f * recoverStep(rifle))));
    }

    SUBCASE("a kill") {
        editPlayer(world, kTarget, [](PlayerState &player) { player.health = 1; });
        shootAt(world, kShooter, targetPoint(world, kTarget, HitZone::Body));
        const GameEvent death = theEvent(world, EventType::Death);
        CHECK(int{death.player} == kTarget);
        CHECK(int{death.other} == kShooter);
        CHECK(int{death.param} == int{rifleId});
    }
}

// Criterion R5 (PLAN 8 "Spread", ADR 6.5), and the worry "the spread of the crosshair stays that of
// the base weapon". During a switch the old weapon is still in hand.
TEST_CASE(
    "signature weapon: currentSpread follows the row of the weapon in hand (Bolt and Mast and "
    "table: 4 hands and 4 stances)") {
    struct Hand {
        std::string name;
        std::uint8_t inHand;
        std::uint8_t pending;
    };
    const std::vector<Hand> hands = {
        {"slot 1", kBaseSlot, 0},
        {"slot 2", kSignatureSlot, 0},
        {"slot 1 and a switch to slot 2", kBaseSlot, kSignatureSlot},
        {"slot 2 and a switch to slot 1", kSignatureSlot, kBaseSlot},
    };
    for (const std::uint8_t character : {bolt(), mast()}) {
        const std::string codeName(characterTable()[character].codeName);
        CAPTURE(codeName);
        ArmedWorld round(character);
        for (const Hand &hand : hands) {
            CAPTURE(hand.name);
            const WeaponRow row = rowOf(character, hand.inHand);
            WorldState state = round.world.state();
            PlayerState &player = state.players[static_cast<std::size_t>(kShooter)];
            player.weaponSlot = hand.inHand;
            player.pendingSlot = hand.pending;
            player.switchTimer = hand.pending == 0 ? 0 : kSwitchTicks / 2;

            player.grounded = true;
            player.crouched = false;
            player.velocity = glm::vec3(0.0f);
            CHECK(isNear(currentSpread(state, kShooter), row.spreadStill, kSpreadTolerance));
            player.velocity = {kSpreadSpeedMax, 0.0f, 0.0f};
            CHECK(isNear(currentSpread(state, kShooter), row.spreadStill + row.spreadMove,
                         kSpreadTolerance));
            player.grounded = false;
            CHECK(isNear(currentSpread(state, kShooter),
                         row.spreadStill + row.spreadMove + row.spreadAir, kSpreadTolerance));
            player.grounded = true;
            player.crouched = true;
            player.velocity = glm::vec3(0.0f);
            CHECK(isNear(currentSpread(state, kShooter), row.spreadStill * kCrouchSpreadFactor,
                         kSpreadTolerance));
        }
    }
}

// Criterion R5: the shot itself has the spread of the rifle. 100 single shots at the west wall, at
// right angles and with no recoil. The generator goes on from shot to shot.
TEST_CASE("signature weapon: the shots of the long rifle scatter over its own disc") {
    const float narrow = baseRow().spreadStill;
    const float wide = rowOf(mast(), kSignatureSlot).spreadStill;
    REQUIRE(wide > 2.0f * narrow);
    ArmedWorld round(mast());
    World &world = round.world;

    float largest = 0.0f;
    for (int shot = 1; shot <= 100; ++shot) {
        takeInHand(world, kSignatureSlot);
        advance(world, kShooter, wallFire());
        const GameEvent impact = theEvent(world, EventType::Impact);
        const glm::vec3 way = impact.pos2 - impact.pos;
        largest = std::max(largest, std::hypot(way.y, way.z) / std::abs(way.x));
    }
    CAPTURE(largest);
    CHECK(largest > 2.0f * narrow);
    CHECK(largest <= wide + 0.001f);
}
