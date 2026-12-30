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

// The pull, the slow of a trigger and the damage reduction.

namespace {

// The speed that `slot` gets from rest in one tick of full forward.
float firstGain(World world, int slot) {
    shots::editPlayer(world, slot, [](PlayerState &player) { player.velocity = glm::vec3(0.0f); });
    advance(world, slot, forwardCmd());
    return flatSpeed(world, slot);
}

constexpr glm::vec3 kTrap{0.0f, 0.0f, 0.0f};

// A waiting trigger of slot 0 at `kTrap`, and nobody near it.
SkillWorld &waitingTrigger(SkillWorld &round, std::int32_t ticks) {
    sendAwayAllBut(round.world, {});
    setAreas(round.world, {roster::areaOf(snare(), kTrap, kUser, ticks)});
    return round;
}

} // namespace

// Criterion R10.
TEST_CASE("pull: an enemy gains direction times amount toward the point from the raised origin") {
    SkillWorld round(drag());
    World &world = round.world;
    sendAwayAllBut(world, {kUser});
    placeInAir(world, kUser, {-512.0f, 0.0f, 200.0f});
    const UserCmd cmd = viewCmd(0.0f, 0.0f);
    const glm::vec3 point = aimedPoint(world, drag(), cmd);
    // The second enemy stands so that no direction is left.
    placeInAir(world, kEnemy, point + glm::vec3(90.0f, -120.0f, 60.0f));
    placeInAir(world, kSecondEnemy, point - kKnockbackRaise);
    REQUIRE(playerOf(world, kSecondEnemy).origin + kKnockbackRaise == point);
    shots::editPlayer(world, kEnemy, [](PlayerState &player) {
        player.velocity = glm::vec3(-30.0f, 20.0f, 10.0f); // the pull adds to it
    });
    World idle = world;
    advance(idle, kUser, cmd);
    const glm::vec3 raised = playerOf(world, kEnemy).origin + kKnockbackRaise;
    useSkill(world, drag(), cmd);
    CHECK(isNearVector(gainOf(world, idle, kEnemy),
                       glm::normalize(point - raised) * drag().row().amount));
    CHECK_FALSE(isTouched(world, idle, kSecondEnemy));
}

// Criterion R10 (decision 157).
TEST_CASE("pull: another player stops a pulled player") {
    for (const bool isBlocked : {false, true}) {
        CAPTURE(isBlocked);
        SkillWorld round(drag());
        World &world = round.world;
        sendAwayAllBut(world, {kUser});
        placeOnGround(world, kUser, {-300.0f, 0.0f, 24.0f});
        placeOnGround(world, kEnemy, {200.0f, 0.0f, 24.0f});
        const glm::vec3 blocker{150.0f, 0.0f, 24.0f};
        if (isBlocked) {
            placeOnGround(world, kTeammate, blocker);
        }
        useSkill(world, drag(), viewAt(shots::eyeOf(world, kUser), kTrap));
        BrokenTicks overlapping;
        for (int n = 1; n <= 100; ++n) {
            advance(world);
            overlapping.add(n, overlapCount(world) > 0);
        }
        CHECK(overlapping.count == 0);
        CHECK((playerOf(world, kEnemy).origin.x < blocker.x) == !isBlocked);
        if (isBlocked) {
            CHECK(playerOf(world, kTeammate).origin == blocker);
        }
    }
}

// Criterion R11, and the worry "a trigger slows its own team".
TEST_CASE("slow trigger: it waits for its own team and an enemy fires it (both sides of the "
          "radius)") {
    SkillWorld round(snare());
    World &world = waitingTrigger(round, snare().row().durationTicks).world;
    placeOnGround(world, kUser, {-40.0f, 0.0f, 24.0f});
    placeOnGround(world, kTeammate, {40.0f, 0.0f, 24.0f});
    const float radius = snare().row().radius;
    const auto standAt = [&](int slot, float distance) {
        placeOnGround(world, slot, {0.0f, std::sqrt(distance * distance - 24.0f * 24.0f), 24.0f});
    };
    standAt(kEnemy, radius + 0.5f);
    constexpr int kWait = 10;
    rounds::idle(world, kWait);
    CHECK(world.state().areas[0].ticksLeft == snare().row().durationTicks - kWait);
    for (const int slot : {kUser, kTeammate, kEnemy}) {
        CAPTURE(slot);
        CHECK(running(playerOf(world, slot).slowEffect) == kNotRunning);
    }

    standAt(kEnemy, radius - 0.5f);
    placeOnGround(world, kSecondEnemy, {0.0f, -60.0f, 24.0f}); // inside too
    placeOnGround(world, kThirdEnemy, {0.0f, -100.0f, 24.0f}); // inside and dead
    kill(world, kThirdEnemy);
    advance(world);
    const Running fresh{snare().row().triggerTicks, snare().id()};
    CHECK(activeAreas(world) == 0);
    CHECK(running(playerOf(world, kEnemy).slowEffect) == fresh);
    CHECK(running(playerOf(world, kSecondEnemy).slowEffect) == fresh);
    CHECK(running(playerOf(world, kThirdEnemy).slowEffect) == kNotRunning);
    CHECK(running(playerOf(world, kUser).slowEffect) == kNotRunning);
    CHECK(running(playerOf(world, kTeammate).slowEffect) == kNotRunning);
}

// Criterion R11, and the worry "a trigger slows for the wrong time". A real use, so an enemy that
// already stands there fires it in the next tick.
TEST_CASE("slow trigger: the slow acts on exactly its ticks of moves after the tick of the use") {
    SkillWorld round(snare());
    World &world = round.world;
    sendAwayAllBut(world, {kUser, kEnemy});
    const float normal = firstGain(world, kEnemy);
    const float slowed = normal * snare().row().amount;
    const UserCmd cmd = viewAt(shots::eyeOf(world, kUser), {0.0f, -40.0f, 0.0f});
    useSkill(world, snare(), cmd);
    CHECK(activeAreas(world) == 1); // not in the tick of the use
    CHECK(running(playerOf(world, kEnemy).slowEffect) == kNotRunning);
    CHECK(isNear(firstGain(world, kEnemy), slowed, 0.01f)); // move 1, in the next tick
    const int ticks = snare().row().triggerTicks;
    rounds::idle(world, ticks - 1);
    CHECK(isNear(firstGain(world, kEnemy), slowed, 0.01f)); // the last move
    advance(world);
    CHECK(isNear(firstGain(world, kEnemy), normal, 0.01f));
}

// Criterion R11: a waiting trigger slows nobody. The enemy inside moves after the user, so the
// trigger already lies there in the tick of the use.
TEST_CASE("slow trigger: it does not slow an enemy inside before it fires") {
    SkillWorld round(snare());
    World &world = round.world;
    sendAwayAllBut(world, {kUser, kEnemy});
    const float normal = firstGain(world, kEnemy);
    Commands cmds{};
    cmds[kUser] = viewAt(shots::eyeOf(world, kUser), {0.0f, -40.0f, 0.0f}, snare().button());
    cmds[kEnemy] = forwardCmd();
    world.tick(cmds);
    REQUIRE(uses(world) == useOf(snare()));
    REQUIRE(glm::distance(world.state().areas[0].origin, playerOf(world, kEnemy).origin) <
            snare().row().radius);
    CHECK(isNear(flatSpeed(world, kEnemy), normal, 0.01f));
}

// Criterion R11: the timers of the areas come first, so a trigger at its end does not fire.
TEST_CASE("slow trigger: it ends after its duration without firing") {
    for (const bool isInTime : {true, false}) {
        CAPTURE(isInTime);
        SkillWorld round(snare());
        World &world = waitingTrigger(round, isInTime ? 2 : 1).world;
        placeOnGround(world, kEnemy, {0.0f, 0.0f, 24.0f});
        advance(world);
        CHECK(activeAreas(world) == 0);
        CHECK((playerOf(world, kEnemy).slowEffect.ticksLeft > 0) == isInTime);
    }
}

// Criterion R11: several slows, a cloud that slows nobody, and a second trigger.
TEST_CASE("slow trigger: the smallest slow counts and a new one replaces a running one and a cloud "
          "slows nobody") {
    SkillWorld round(snare());
    World &world = round.world;
    sendAwayAllBut(world, {kUser, kEnemy});
    const glm::vec3 spot = playerOf(world, kEnemy).origin;
    const float normal = firstGain(world, kEnemy);

    World clouded = world;
    setAreas(clouded, {roster::areaOf(smoke(), spot, kUser, 100)});
    CHECK(isNear(firstGain(clouded, kEnemy), normal, 0.01f));

    shots::editPlayer(world, kEnemy,
                      [](PlayerState &player) { player.slowEffect = effectOf(snare(), 20); });
    World both = world;
    setAreas(both, {skills::areaOf(spot, kUser, 100)});
    const float smallest = std::min(snare().row().amount, slowField().row().amount);
    CHECK(isNear(firstGain(both, kEnemy), normal * smallest, 0.01f));

    setAreas(world, {roster::areaOf(snare(), spot, kUser, 100)});
    advance(world);
    CHECK(running(playerOf(world, kEnemy).slowEffect) ==
          Running{snare().row().triggerTicks, snare().id()});
}

// Criterion R12: step 4 of the damage steps comes before the shield.
TEST_CASE(
    "damage reduction: a trace takes floor of damage times the rest before the shield (table: "
    "base weapon and lance)") {
    const float rest = 1.0f - brace().row().amount;
    for (const std::uint8_t weaponSlot : {kBaseSlot, kSignatureSlot}) {
        CAPTURE(weaponSlot);
        SkillWorld round(skillConfig(brace().character, lance().character));
        World &world = round.world;
        sendAwayAllBut(world, {kUser, kEnemy});
        loadout::takeInHand(world, weaponSlot, kEnemy);
        constexpr std::int32_t kShield = 1;
        shots::editPlayer(world, kUser, [](PlayerState &player) {
            player.shield = kShield;
            player.shieldEffect = effectOf(cover(), 100);
        });
        World plain = world;
        const glm::vec3 body = shots::targetPoint(world, kUser, HitZone::Body);
        shots::shootAt(plain, kEnemy, body);
        const float full = shots::theEvent(plain, EventType::Damage).amount;

        useSkill(world, brace());
        REQUIRE(running(playerOf(world, kUser).reductionEffect) ==
                Running{brace().row().durationTicks, brace().id()});
        shots::shootAt(world, kEnemy, body);
        const float reduced = std::floor(full * rest);
        REQUIRE(reduced < full);
        CHECK(shots::theEvent(world, EventType::Damage).amount == reduced);
        CHECK(playerOf(world, kUser).shield == 0);
        CHECK(playerOf(world, kUser).health ==
              kFullHealth + kShield - static_cast<std::int32_t>(reduced));
    }
}

// Criterion R12: the duration from both sides, and an equal reduction renews a running one.
TEST_CASE("damage reduction: it covers its duration and an equal one renews it") {
    SkillWorld round(brace());
    World &world = round.world;
    sendAwayAllBut(world, {kUser, kEnemy});
    const glm::vec3 body = shots::targetPoint(world, kUser, HitZone::Body);
    const auto damageNow = [&body](World shot) {
        shots::shootAt(shot, kEnemy, body);
        return shots::theEvent(shot, EventType::Damage).amount;
    };
    const float full = damageNow(world);
    const float reduced = std::floor(full * (1.0f - brace().row().amount));
    useSkill(world, brace());
    rounds::idle(world, brace().row().durationTicks - 2);
    CHECK(damageNow(world) == reduced);
    World over = world;
    advance(over);
    CHECK(damageNow(over) == full);

    shots::editPlayer(world, kUser, [](PlayerState &player) { player.cooldowns.fill(0); });
    advance(world);
    REQUIRE(playerOf(world, kUser).reductionEffect.ticksLeft <= 1);
    useSkill(world, brace());
    CHECK(running(playerOf(world, kUser).reductionEffect) ==
          Running{brace().row().durationTicks, brace().id()});
}
