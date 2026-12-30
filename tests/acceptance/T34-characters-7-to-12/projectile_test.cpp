#include "newcomers.h"

#include <algorithm>
#include <cstdint>
#include <vector>

using namespace p341;
using namespace players;
using namespace newcomers;

// The dart gun, a projectile with no splash, and the push of the thumper at the own feet.

namespace {

// The south shelf of `arena01` is 192 units high and a player steps up 18 (PLAN 7). A player whose
// origin rises by less than the difference does not get onto it.
constexpr float kShelfHeight = 192.0f;

float leastRiseToShelf() { return kShelfHeight - MoveTuning{}.stepHeight; }

// How far slot 0 rises above its place on the flat floor in `ticks` ticks. It looks down at its own
// feet and uses no skill. It jumps in tick `jumpTick` and fires from tick `fireTick` on: once, or
// in each tick.
float riseOf(const World &start, int ticks, int jumpTick, int fireTick, bool isHeld) {
    World world = start;
    const float floorZ = playerOf(world, kUser).origin.z;
    float highest = floorZ;
    for (int tick = 0; tick < ticks; ++tick) {
        std::uint16_t buttons = 0;
        if (tick == jumpTick || (isHeld && tick > jumpTick && tick % 2 == 0)) {
            buttons |= kButtonJump;
        }
        if (tick == fireTick || (isHeld && tick > fireTick)) {
            buttons |= kButtonFire;
        }
        advance(world, kUser, skills::viewCmd(0.0f, -kMaxPitch, buttons));
        highest = std::max(highest, playerOf(world, kUser).origin.z);
    }
    return highest - floorZ;
}

} // namespace

// Criterion R24. The head box is inside the body box, so the dart is fast enough to reach both in
// one tick.
TEST_CASE("dart gun: a direct hit has the damage of its zone and nobody beside it gets anything "
          "(table: 3 zones)") {
    for (const HitZone zone : {HitZone::Head, HitZone::Body, HitZone::Legs}) {
        CAPTURE(zone);
        GunWorld round(dartGun());
        World &world = round.world;
        sendAwayAllBut(world, {kEnemy});
        placeOnGround(world, kSecondEnemy, playerOf(world, kEnemy).origin + glm::vec3(0, 40, 0));
        World idle = world;
        const glm::vec3 point = shots::targetPoint(world, kEnemy, zone);
        roster::setProjectiles(
            world, {roster::projectileOf(dartGun(), kUser, point - glm::vec3(20.0f, 0.0f, 0.0f),
                                         {3000.0f, 0.0f, 0.0f})});
        advance(world);
        advance(idle);
        const GameEvent damage = shots::theEvent(world, EventType::Damage);
        CHECK(int{damage.player} == kEnemy);
        CHECK(damage.zone == zone);
        CHECK(damage.amount == shots::expectedDamage(dartGun().row(), 1.0f, zone));
        CHECK(playerOf(world, kEnemy).velocity == playerOf(idle, kEnemy).velocity);
        CHECK_FALSE(isTouched(world, idle, kSecondEnemy));
        CHECK(roster::activeProjectiles(world) == 0);
    }
}

// Criterion R24: a real shot, and an impact on the floor under two enemies.
TEST_CASE("dart gun: a shot flies with its speed and an impact on the map hurts nobody") {
    GunWorld round(dartGun());
    World &world = round.world;
    sendAwayAllBut(world, {kUser, kEnemy});
    const glm::vec3 floor = playerOf(world, kEnemy).origin - glm::vec3(20.0f, 0.0f, 24.0f);
    const World before = world;
    advance(world, kUser, shots::shotCmd(world, kUser, floor));
    REQUIRE(roster::activeProjectiles(world) == 1);
    CHECK(isNear(glm::length(world.state().projectiles[0].velocity),
                 dartGun().row().projectileSpeed, 0.1f));
    bool hasImpact = false;
    for (int n = 0; n < 20 && roster::activeProjectiles(world) > 0; ++n) {
        advance(world);
        hasImpact = hasImpact || !shots::eventsOf(world, EventType::Impact).empty();
        CHECK(shots::eventsOf(world, EventType::Damage).empty());
    }
    CHECK(hasImpact);
    CHECK_FALSE(isTouched(world, before, kEnemy));
    CHECK(playerOf(world, kUser).health == playerOf(before, kUser).health);
}

// Criterion R24, and the worry "the thumper opens the south shelf". The jump is in tick 20.
TEST_CASE("thumper: a jump with one shot at the own feet stays under the south shelf at every "
          "delay") {
    GunWorld round(thumper());
    World &world = round.world;
    sendAwayAllBut(world, {kUser});
    signature::setHealth(world, kUser, signature::kToughHealth);
    constexpr int kJump = 20;
    constexpr int kTicks = 300;
    constexpr int kNever = -1;
    const float jumpOnly = riseOf(world, kTicks, kJump, kNever, false);
    float highest = 0.0f;
    int highestDelay = 0;
    // A jump lasts under 90 ticks.
    for (int fire = 0; fire <= kJump + 90; ++fire) {
        const float rise = riseOf(world, kTicks, kJump, fire, false);
        if (rise > highest) {
            highest = rise;
            highestDelay = fire - kJump;
        }
    }
    CAPTURE(jumpOnly);
    CAPTURE(highestDelay);
    CHECK(highest > 2.0f * jumpOnly); // the shot does push
    CHECK(highest < leastRiseToShelf());
}

// The design: a later shot does not lift the player higher, because it comes when the player falls.
TEST_CASE("thumper: a held trigger with a jump at each landing stays under the south shelf too") {
    GunWorld round(thumper());
    World &world = round.world;
    sendAwayAllBut(world, {kUser});
    signature::setHealth(world, kUser, signature::kToughHealth);
    float highest = 0.0f;
    for (int fire = 0; fire < 90; fire += 3) {
        highest = std::max(highest, riseOf(world, 6 * thumper().row().fireInterval, 0, fire, true));
    }
    CHECK(highest < leastRiseToShelf());
}
