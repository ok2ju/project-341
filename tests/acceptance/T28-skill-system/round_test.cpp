#include "skills.h"

#include <cstddef>
#include <cstdint>

using namespace p341;
using namespace players;
using namespace skills;
using shots::editPlayer;

// How the storage of the skills ends: at a death, in RoundEnd and at a round start.

namespace {

constexpr std::int32_t kLong = 100; // ticks of a restored effect that must not end by itself
constexpr std::int32_t kTicks = 3;  // ticks of a restored effect that ends in the case
constexpr std::int32_t kShield = 20;

} // namespace

// Criterion R9 and night choice 11, and the worry "the slow ends when the owner dies". A lower slot
// acts first, so the victim dies before its own move and after it.
TEST_CASE("death: it ends the three effects of the victim and its area goes on (both slots as the "
          "victim)") {
    for (const int victim : {kUser, kEnemy}) {
        CAPTURE(victim);
        const int attacker = victim == kUser ? kEnemy : kUser;
        SkillWorld round(skillConfig(mast(), mast()));
        World &world = round.world;
        editPlayer(world, victim, [](PlayerState &player) {
            player.health = 1;
            player.shield = 1;
            player.gravityEffect = effectOf(floatSkill(), kLong);
            player.shieldEffect = effectOf(guard(), kLong);
            player.healEffect = effectOf(mend(), kLong);
        });
        setAreas(world, {areaOf(playerOf(world, attacker).origin, victim, kLong)});
        shots::shootAt(world, attacker, shots::targetPoint(world, victim, HitZone::Body));
        const PlayerState &dead = playerOf(world, victim);
        REQUIRE_FALSE(dead.alive);
        CHECK(running(dead.gravityEffect) == kNotRunning);
        CHECK(running(dead.shieldEffect) == kNotRunning);
        CHECK(running(dead.healEffect) == kNotRunning);
        CHECK(dead.shield == 0);

        CHECK(world.state().areas[0].ticksLeft == kLong - 1);
        const MoveTuning &move = world.config().move;
        advance(world, attacker, forwardCmd());
        CHECK(world.state().areas[0].ticksLeft == kLong - 2);
        CHECK(isNear(flatSpeed(world, attacker),
                     move.groundAccel * kTickSeconds * move.maxSpeed * slowField().row().amount,
                     kSpeedTolerance));
    }
}

// Criterion R9 and night choice 12: everything but the heal goes on in RoundEnd. `mend_test.cpp`
// has the heal.
TEST_CASE("round end: the gravity and the shield time and the cooldowns and the areas go on") {
    SkillWorld round(floatSkill());
    World &world = round.world;
    REQUIRE(world.config().roundEndTicks > kTicks + 3);
    rounds::winRound(world, rounds::kTeamA);
    placeInAir(world, kUser, {0.0f, 0.0f, 200.0f});
    editPlayer(world, kUser, [](PlayerState &player) {
        player.cooldowns.fill(kTicks);
        player.shield = kShield;
        player.gravityEffect = effectOf(floatSkill(), kTicks);
        player.shieldEffect = effectOf(guard(), kTicks);
    });
    setAreas(world, {areaOf(kEnemySpot, kUser, kTicks)});
    for (int n = 1; n <= kTicks + 2; ++n) {
        CAPTURE(n);
        const float before = playerOf(world, kUser).velocity.z;
        advance(world);
        REQUIRE(world.state().phase == MatchPhase::RoundEnd);
        const PlayerState &player = playerOf(world, kUser);
        const std::int32_t left = n < kTicks ? kTicks - n : 0;
        CHECK(player.shield == (left > 0 ? kShield : 0));
        CHECK(player.shieldEffect.ticksLeft == left);
        CHECK(player.gravityEffect.ticksLeft == left);
        CHECK(isNear(before - player.velocity.z,
                     gravityStep(world) * (left > 0 ? floatSkill().row().amount : 1.0f),
                     kSpeedTolerance));
        CHECK(world.state().areas[0].ticksLeft == left);
        for (const std::int32_t cooldown : player.cooldowns) {
            CHECK(cooldown == left);
        }
    }
}

// ADR 8, the table of the phases: MatchEnd runs step 1 only, and the timers are step 2. The row of
// Playing shows that the same state counts there.
TEST_CASE("match end: no cooldown and no effect and no area counts (table: Playing and MatchEnd)") {
    for (const bool isMatchEnd : {false, true}) {
        CAPTURE(isMatchEnd);
        SkillWorld round(floatSkill());
        World &world = round.world;
        editState(world, [isMatchEnd](WorldState &state) {
            state.phase = isMatchEnd ? MatchPhase::MatchEnd : MatchPhase::Playing;
            PlayerState &player = state.players[kUser];
            player.health = 1;
            player.cooldowns.fill(kLong);
            player.shield = kShield;
            player.gravityEffect = effectOf(floatSkill(), kLong);
            player.shieldEffect = effectOf(guard(), kLong);
            player.healEffect = effectOf(mend(), kLong);
        });
        setAreas(world, {areaOf(kEnemySpot, kUser, kLong)});
        const PlayerState before = playerOf(world, kUser);
        rounds::idle(world, kTicks);
        const PlayerState &player = playerOf(world, kUser);
        const std::int32_t left = isMatchEnd ? kLong : kLong - kTicks;
        for (const std::int32_t cooldown : player.cooldowns) {
            CHECK(cooldown == left);
        }
        CHECK(player.gravityEffect.ticksLeft == left);
        CHECK(player.shieldEffect.ticksLeft == left);
        CHECK(player.healEffect.ticksLeft == left);
        CHECK(world.state().areas[0].ticksLeft == left);
        CHECK(rounds::sameBytes(player, before) == isMatchEnd);
    }
}

// Criterion A6 (PLAN 11, decision 157), and the worries "an area or a cooldown or an effect
// survives the round start" and "the round start test passes because the effect was already over".
// The fields are set in the last tick of RoundEnd with their full time. A second world plays the
// same rounds with no skill at all.
TEST_CASE("round start: no cooldown and no effect and no area is left and play goes on as without "
          "them") {
    MatchConfig config = skillConfig(mast(), mast());
    config.freezeTicks = rounds::kFreeze;
    config.roundEndTicks = rounds::kRoundEnd;
    const MapData map = arena();
    World plain;
    World used;
    for (World *world : {&plain, &used}) {
        loadWorld(*world, map, config);
        rounds::playRound(*world, rounds::kTeamA);
    }
    editState(used, [&map](WorldState &state) {
        for (const int slot : kActiveSlots) {
            PlayerState &player = state.players[static_cast<std::size_t>(slot)];
            player.cooldowns.fill(mend().row().cooldownTicks);
            player.shield = kShieldCap;
            player.gravityEffect = effectOf(floatSkill(), floatSkill().row().durationTicks);
            player.shieldEffect = effectOf(guard(), guard().row().durationTicks);
            player.healEffect = effectOf(mend(), mend().row().durationTicks);
        }
        // Every spawn point is in an area of each team.
        for (std::size_t i = 0; i < state.areas.size(); ++i) {
            const glm::vec3 spot = map.spawns[(i / 2) % map.spawns.size()].origin;
            state.areas[i] =
                areaOf(spot, i % 2 == 0 ? kUser : kEnemy, slowField().row().durationTicks);
        }
    });

    rounds::idle(plain, 1);
    rounds::idle(used, 1);
    REQUIRE(used.state().phase == MatchPhase::Freeze);
    REQUIRE(used.state().phaseTimer == 1);
    for (const int slot : kActiveSlots) {
        CAPTURE(slot);
        const PlayerState &player = playerOf(used, slot);
        CHECK(running(player.gravityEffect) == kNotRunning);
        CHECK(running(player.shieldEffect) == kNotRunning);
        CHECK(running(player.healEffect) == kNotRunning);
        CHECK(player.shield == 0);
        for (const std::int32_t cooldown : player.cooldowns) {
            CHECK(cooldown == 0);
        }
    }
    CHECK(activeAreas(used) == 0);

    BrokenTicks differing;
    for (int n = 1; n <= 200; ++n) {
        const UserCmd cmd =
            forwardCmd(static_cast<float>(n), n % 50 == 0 ? kButtonJump : std::uint16_t{0});
        rounds::advanceAll(plain, cmd);
        rounds::advanceAll(used, cmd);
        differing.add(n, used.hash() != plain.hash());
    }
    REQUIRE(used.state().phase == MatchPhase::Playing);
    CAPTURE(differing.firstTick);
    CHECK(differing.count == 0);
}
