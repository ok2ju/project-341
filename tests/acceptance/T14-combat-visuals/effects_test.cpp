#include <doctest/doctest.h>

#include "visuals.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <tuple>
#include <vector>

using namespace p341;
using namespace players;
using namespace shots;
using namespace weapons;
using namespace visuals;

namespace {

std::uint8_t slot8(int slot) { return static_cast<std::uint8_t>(slot); }

// The events as `sim` emits them (ADR 6.7, notes.md): an Impact from the eye to the end point of
// the trace, a Damage at the hit point, and a Death that carries no point.
GameEvent impactEvent(int shooter, std::uint8_t other, glm::vec3 eye, glm::vec3 end) {
    return {.type = EventType::Impact,
            .player = slot8(shooter),
            .other = other,
            .pos = eye,
            .pos2 = end};
}

GameEvent damageEvent(int victim, int attacker, glm::vec3 hit) {
    return {.type = EventType::Damage,
            .player = slot8(victim),
            .other = slot8(attacker),
            .zone = HitZone::Body,
            .amount = 20.0f,
            .pos = hit};
}

GameEvent deathEvent(int victim, int attacker) {
    return {.type = EventType::Death,
            .player = slot8(victim),
            .other = slot8(attacker),
            .zone = HitZone::Body};
}

// The particles that the table of plan.md gives to each event of `events` are in the pool, with
// the place, the colour and the ticks of the rules. For the pool right after the one call of
// `tickEffects` that got `events`. Two events of one list must not share a point.
void checkPlaces(const ParticlePool &pool, std::span<const GameEvent> events,
                 const WorldState &state) {
    const std::vector<Particle> tracers = ofKind(pool.particles(), ParticleKind::Tracer);
    const std::vector<Particle> sparks = ofKind(pool.particles(), ParticleKind::Spark);
    const std::vector<Particle> flashes = ofKind(pool.particles(), ParticleKind::HitFlash);
    const std::vector<Particle> bursts = ofKind(pool.particles(), ParticleKind::DeathBurst);

    for (const GameEvent &event : events) {
        const std::string eventName = name(event.type);
        const std::string eventPos = visuals::text(event.pos);
        const std::string eventPos2 = visuals::text(event.pos2);
        CAPTURE(eventName);
        CAPTURE(eventPos);
        CAPTURE(eventPos2);

        if (event.type == EventType::Impact && event.pos != event.pos2) {
            int tracersToTheEndPoint = 0;
            int tracersFarFromTheEye = 0;
            int tracersWithOtherTicks = 0;
            for (const Particle &tracer : tracers) {
                if (!isNearPlace(tracer.pos2, event.pos2)) {
                    continue;
                }
                ++tracersToTheEndPoint;
                const float fromEye = glm::distance(tracer.pos, event.pos);
                tracersFarFromTheEye += fromEye <= kTracerStartOffset + kPlaceTolerance ? 0 : 1;
                tracersWithOtherTicks += tracer.ticksLeft == kTracerTicks ? 0 : 1;
            }
            CHECK(tracersToTheEndPoint == 1);
            CHECK(tracersFarFromTheEye == 0);
            CHECK(tracersWithOtherTicks == 0);
        }
        if (event.type == EventType::Impact && event.other == kNone) {
            int sparksAtTheEndPoint = 0;
            int sparksWithOtherTicks = 0;
            for (const Particle &spark : sparks) {
                if (isNearPlace(spark.pos, event.pos2)) {
                    ++sparksAtTheEndPoint;
                    sparksWithOtherTicks += spark.ticksLeft == kSparkTicks ? 0 : 1;
                }
            }
            CHECK(sparksAtTheEndPoint == kSparksPerImpact);
            CHECK(sparksWithOtherTicks == 0);
        }
        if (event.type == EventType::Damage) {
            int flashesAtTheHitPoint = 0;
            int flashesWithOtherTicks = 0;
            for (const Particle &flash : flashes) {
                if (isNearPlace(flash.pos, event.pos)) {
                    ++flashesAtTheHitPoint;
                    flashesWithOtherTicks += flash.ticksLeft == kHitFlashTicks ? 0 : 1;
                }
            }
            CHECK(flashesAtTheHitPoint == 1);
            CHECK(flashesWithOtherTicks == 0);
        }
        if (event.type == EventType::Death) {
            const PlayerState &victim = scene::playerOf(state, event.player);
            const glm::vec3 mins = victim.origin + kPlayerMins;
            const glm::vec3 maxs = victim.origin + playerMaxs(victim.crouched);
            const glm::vec3 colour = teamOf(event.player) == 0 ? kTeamColorA : kTeamColorB;
            const std::string victimBox = visuals::text(mins) + " to " + visuals::text(maxs);
            CAPTURE(victimBox);
            int burstsInTheBox = 0;
            int burstsOfOtherColour = 0;
            int burstsWithOtherTicks = 0;
            for (const Particle &burst : bursts) {
                if (isInside(burst.pos, mins, maxs)) {
                    ++burstsInTheBox;
                    burstsOfOtherColour += burst.color == colour ? 0 : 1;
                    burstsWithOtherTicks += burst.ticksLeft == kDeathBurstTicks ? 0 : 1;
                }
            }
            CHECK(burstsInTheBox == kDeathBurstParticles);
            CHECK(burstsOfOtherColour == 0);
            CHECK(burstsWithOtherTicks == 0);
        }
    }
}

// The kind, the two points and the ticks of each particle, sorted, so that two pools compare in
// any order.
using ParticleKey = std::tuple<int, float, float, float, float, float, float, std::int32_t>;

std::vector<ParticleKey> keysOf(const ParticlePool &pool) {
    std::vector<ParticleKey> keys;
    for (const Particle &particle : pool.particles()) {
        keys.emplace_back(static_cast<int>(particle.kind), particle.pos.x, particle.pos.y,
                          particle.pos.z, particle.pos2.x, particle.pos2.y, particle.pos2.z,
                          particle.ticksLeft);
    }
    std::sort(keys.begin(), keys.end());
    return keys;
}

int countOf(const ParticlePool &pool, ParticleKind kind) {
    return static_cast<int>(ofKind(pool.particles(), kind).size());
}

} // namespace

// Criterion A2, the table of `tickEffects` in plan.md, and the worries "sparks appear on a player
// hit", "a tracer ends away from the end point of the shot", "the hit flash is away from the hit
// point" and "the death burst is at the wrong spot". Each row gives its events to an empty pool in
// one call.
TEST_CASE("effects: each event adds the particles of its row (table: 9 rows and every other "
          "event type)") {
    REQUIRE(kSparksPerImpact > 0);
    REQUIRE(kDeathBurstParticles > 0);
    REQUIRE(kTracerTicks > 0);
    REQUIRE(kSparkTicks > 0);
    REQUIRE(kHitFlashTicks > 0);
    REQUIRE(kDeathBurstTicks > 0);
    const int sparks = kSparksPerImpact;
    const int burst = kDeathBurstParticles;

    // Slot 5 of team B stands, and slot 0 of team A is crouched. Their boxes are far apart.
    PlayingWorld round;
    World &world = round.world;
    place(world, kTarget, {300.0f, -200.0f, 24.0f}, true);
    place(world, kShooter, {-300.0f, 150.0f, 24.0f}, true, true);
    const WorldState state = world.state();

    const glm::vec3 eye{-128.0f, 0.0f, 50.0f};
    const glm::vec3 wallEnd{-1024.0f, 37.0f, 80.0f};
    const glm::vec3 secondWallEnd{-1024.0f, -90.0f, 12.0f};
    const glm::vec3 bodyEnd{113.0f, 4.0f, 30.0f};
    const glm::vec3 hit{113.0f, 5.0f, 31.0f};
    const glm::vec3 spot{64.0f, 64.0f, 64.0f};

    struct Row {
        std::string name;
        std::vector<GameEvent> events;
        KindCounts counts; // Tracer, Spark, HitFlash, DeathBurst
    };
    const std::vector<Row> rows = {
        {"Impact on the map", {impactEvent(kShooter, kNone, eye, wallEnd)}, {1, sparks, 0, 0}},
        {"Impact on a player", {impactEvent(kShooter, slot8(kTarget), eye, bodyEnd)}, {1, 0, 0, 0}},
        {"Impact on the map with pos = pos2",
         {impactEvent(kShooter, kNone, spot, spot)},
         {0, sparks, 0, 0}},
        {"Impact on a player with pos = pos2",
         {impactEvent(kShooter, slot8(kTarget), spot, spot)},
         {0, 0, 0, 0}},
        {"Damage", {damageEvent(kTarget, kShooter, hit)}, {0, 0, 1, 0}},
        {"Death of a standing player of team B", {deathEvent(kTarget, kShooter)}, {0, 0, 0, burst}},
        {"Death of a crouched player of team A", {deathEvent(kShooter, kTarget)}, {0, 0, 0, burst}},
        {"two Impact events on the map",
         {impactEvent(kShooter, kNone, eye, wallEnd),
          impactEvent(kShooter, kNone, eye, secondWallEnd)},
         {2, 2 * sparks, 0, 0}},
        {"every row in one list",
         {impactEvent(kShooter, kNone, eye, wallEnd),
          impactEvent(kShooter, slot8(kTarget), eye, bodyEnd), damageEvent(kTarget, kShooter, hit),
          deathEvent(kTarget, kShooter), deathEvent(kShooter, kTarget)},
         {2, sparks, 1, 2 * burst}},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        auto effects = std::make_unique<Effects>();
        tickEffects(*effects, row.events, state);
        CHECK(kindCounts(effects->pool) == row.counts);
        checkPlaces(effects->pool, row.events, state);
    }

    // Every other event type adds nothing. MatchPhase is the last value of the enum.
    for (int value = 0; value <= static_cast<int>(EventType::MatchPhase); ++value) {
        const auto type = static_cast<EventType>(value);
        if (type == EventType::Impact || type == EventType::Damage || type == EventType::Death) {
            continue;
        }
        const std::string eventName = name(type);
        CAPTURE(eventName);
        const GameEvent event{.type = type,
                              .player = slot8(kTarget),
                              .other = slot8(kShooter),
                              .param = 1,
                              .zone = HitZone::Body,
                              .amount = 20.0f,
                              .pos = eye,
                              .pos2 = wallEnd};
        auto effects = std::make_unique<Effects>();
        tickEffects(*effects, std::span<const GameEvent>(&event, 1), state);
        CHECK(effects->pool.particles().size() == 0U);
    }
}

// Criterion A2 "no event, no effect" (PLAN 10, decision 132), and the worry "an effect appears
// with no event from health or the alive flag or a position in the state". The state loses health,
// loses a player and gets it back at the next round start, while the effects see no event.
TEST_CASE("effects: a fight adds no particle to effects that get no event") {
    PlayingWorld round;
    World &world = round.world;
    placeDuel(world);
    const glm::vec3 aim = targetPoint(world, kTarget, HitZone::Body);
    const UserCmd fire = shotCmd(world, kShooter, aim);
    // The first hit leaves health, and a later one kills.
    const std::int32_t hitDamage =
        traceDamage(baseRow(), glm::distance(eyeOf(world, kShooter), aim), HitZone::Body);
    REQUIRE(hitDamage > 0);
    editPlayer(world, kTarget, [hitDamage](PlayerState &player) { player.health = hitDamage + 1; });

    auto quiet = std::make_unique<Effects>();
    BrokenTicks withParticles;
    int tick = 0;
    const auto step = [&] {
        ++tick;
        advance(world, kShooter, fire);
        tickEffects(*quiet, {}, world.state());
        withParticles.add(tick, !quiet->pool.particles().empty());
    };

    int damageTicks = 0;
    int deathTicks = 0;
    const int mostTicks = 20 * baseRow().fireInterval;
    while (deathTicks == 0 && tick < mostTicks) {
        step();
        damageTicks += eventsOf(world, EventType::Damage).empty() ? 0 : 1;
        deathTicks += eventsOf(world, EventType::Death).empty() ? 0 : 1;
    }
    // The fight happened: at least two hits, and the last one killed.
    REQUIRE(damageTicks >= 2);
    REQUIRE(deathTicks == 1);
    REQUIRE_FALSE(playerOf(world, kTarget).alive);

    // The next round starts and the dead player stands on its spawn point again.
    for (int i = 0; i < world.config().roundEndTicks + 2; ++i) {
        step();
    }
    REQUIRE(playerOf(world, kTarget).alive);

    CAPTURE(tick);
    CAPTURE(withParticles.firstTick);
    CHECK(withParticles.count == 0);
}

// Criterion A2 "the state alone changes nothing". Impact and Damage carry their own points, so the
// state has no part in their particles.
TEST_CASE("effects: two different states give the same particles for the same events") {
    PlayingWorld round;
    World &world = round.world;
    placeDuel(world);
    const WorldState calm = world.state();
    const WorldState wild = scene::stateWith(world, calm, [](WorldState &state) {
        state.tick += 1000;
        state.sideOfTeamA = 1;
        PlayerState &shooter = scene::playerOf(state, kShooter);
        shooter.origin = {400.0f, 300.0f, 100.0f};
        shooter.velocity = {320.0f, 0.0f, 0.0f};
        shooter.yaw = 77.0f;
        shooter.health = 1;
        shooter.crouched = true;
        shooter.recoilOffset = {3.0f, -2.0f};
        PlayerState &target = scene::playerOf(state, kTarget);
        target.origin = {-700.0f, -600.0f, 24.0f};
        target.health = 0;
        target.alive = false;
    });

    const glm::vec3 eye{-128.0f, 0.0f, 50.0f};
    const std::vector<GameEvent> events = {
        impactEvent(kShooter, kNone, eye, {-1024.0f, 37.0f, 80.0f}),
        impactEvent(kShooter, slot8(kTarget), eye, {113.0f, 4.0f, 30.0f}),
        damageEvent(kTarget, kShooter, {113.0f, 5.0f, 31.0f}),
    };
    auto first = std::make_unique<Effects>();
    auto second = std::make_unique<Effects>();
    tickEffects(*first, events, calm);
    tickEffects(*second, events, wild);

    CHECK(kindCounts(first->pool) == KindCounts{2, kSparksPerImpact, 1, 0});
    CHECK(kindCounts(second->pool) == kindCounts(first->pool));
    CHECK((keysOf(second->pool) == keysOf(first->pool)));
}

// Criterion A2 "the real path" (ADR 7 step 3.5), and the worries "sparks appear on a player hit",
// "a tracer ends away from the end point of the shot", "the hit flash is away from the hit point"
// and "the death burst is at the wrong spot or comes twice". The events of `world.events()` go to
// `tickEffects` after each tick, as `onTick` does.
TEST_CASE("effects: the events of a tick give the tracer and the sparks and the flash and the "
          "burst of a shot") {
    PlayingWorld round;
    World &world = round.world;
    auto effects = std::make_unique<Effects>();
    const ParticlePool &pool = effects->pool;

    SUBCASE("a shot at a wall") {
        advance(world, kShooter, wallFire());
        const GameEvent impact = theEvent(world, EventType::Impact);
        REQUIRE(int{impact.other} == int{kNone});

        tickEffects(*effects, world.events(), world.state());
        CHECK(kindCounts(pool) == KindCounts{1, kSparksPerImpact, 0, 0});
        checkPlaces(pool, world.events(), world.state());
    }

    SUBCASE("a shot at a player") {
        placeDuel(world);
        shootAt(world, kShooter, targetPoint(world, kTarget, HitZone::Body));
        const GameEvent impact = theEvent(world, EventType::Impact);
        REQUIRE(int{impact.other} == kTarget);
        REQUIRE(eventsOf(world, EventType::Damage).size() == 1U);
        REQUIRE(playerOf(world, kTarget).alive);

        tickEffects(*effects, world.events(), world.state());
        CHECK(kindCounts(pool) == KindCounts{1, 0, 1, 0});
        checkPlaces(pool, world.events(), world.state());
    }

    SUBCASE("a kill") {
        placeDuel(world);
        editPlayer(world, kTarget, [](PlayerState &player) { player.health = 1; });
        shootAt(world, kShooter, targetPoint(world, kTarget, HitZone::Body));
        REQUIRE(eventsOf(world, EventType::Death).size() == 1U);
        REQUIRE_FALSE(playerOf(world, kTarget).alive);

        tickEffects(*effects, world.events(), world.state());
        CHECK(kindCounts(pool) == KindCounts{1, 0, 1, kDeathBurstParticles});
        checkPlaces(pool, world.events(), world.state());

        // The player stays dead on the next ticks, and no tick emits a second Death. The burst
        // lives its ticks and no new one comes.
        BrokenTicks withNewBurst;
        BrokenTicks withOtherCount;
        for (std::int32_t call = 1; call <= kDeathBurstTicks; ++call) {
            advance(world);
            tickEffects(*effects, world.events(), world.state());
            int fresh = 0;
            for (const Particle &particle : ofKind(pool.particles(), ParticleKind::DeathBurst)) {
                fresh += particle.ticksLeft == kDeathBurstTicks ? 1 : 0;
            }
            withNewBurst.add(call, fresh != 0);
            const int expected = call < kDeathBurstTicks ? kDeathBurstParticles : 0;
            withOtherCount.add(call, countOf(pool, ParticleKind::DeathBurst) != expected);
        }
        CAPTURE(withNewBurst.firstTick);
        CAPTURE(withOtherCount.firstTick);
        CHECK(withNewBurst.count == 0);
        CHECK(withOtherCount.count == 0);
    }
}
