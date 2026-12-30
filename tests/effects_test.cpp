#include <doctest/doctest.h>

#include "render/effects.h"
#include "render/models.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/view.h"
#include "sim/world_state.h"

#include "acceptance/T32-characters-3-to-6/roster.h"

#include <glm/glm.hpp>

#include <array>
#include <cmath>
#include <memory>
#include <optional>

using namespace p341;

// The rules of the combat visuals that no acceptance test of T14 and T32 covers.

namespace {

// The effects one tick after a shot from `eye` that ended on the map at `end`.
std::unique_ptr<Effects> shotEffects(glm::vec3 eye, glm::vec3 end) {
    const GameEvent impact{.type = EventType::Impact, .player = 0, .pos = eye, .pos2 = end};
    auto effects = std::make_unique<Effects>();
    tickEffects(*effects, {&impact, 1}, WorldState{});
    return effects;
}

Particle tracerOf(const Effects &effects) {
    for (const Particle &particle : effects.pool.particles()) {
        if (particle.kind == ParticleKind::Tracer) {
            return particle;
        }
    }
    FAIL("no tracer");
    return {};
}

} // namespace

TEST_CASE("effects: a particle moves by its velocity on each tick") {
    auto pool = std::make_unique<ParticlePool>();
    for (const ParticleKind kind : {ParticleKind::Spark, ParticleKind::DeathBurst}) {
        REQUIRE(pool->add({.pos = {1.0f, 2.0f, 3.0f},
                           .velocity = {125.0f, 0.0f, -250.0f},
                           .ticksLeft = 5,
                           .kind = kind}));
    }
    pool->advance();
    pool->advance();
    for (const Particle &particle : pool->particles()) {
        CHECK(glm::distance(particle.pos, glm::vec3(3.0f, 2.0f, -1.0f)) < 1e-4f);
    }
}

TEST_CASE("effects: sparks fly back toward the shooter") {
    const glm::vec3 eye{0.0f, 0.0f, 50.0f};
    const glm::vec3 end{300.0f, 0.0f, 50.0f};
    const auto effects = shotEffects(eye, end);
    int sparks = 0;
    for (const Particle &particle : effects->pool.particles()) {
        if (particle.kind == ParticleKind::Spark) {
            ++sparks;
            CHECK(glm::dot(particle.velocity, end - eye) <= 0.0f);
        }
    }
    CHECK(sparks == kSparksPerImpact);
}

TEST_CASE("effects: the tracer of a short shot does not start behind the wall") {
    const auto effects = shotEffects({0.0f, 0.0f, 50.0f}, {5.0f, 0.0f, 50.0f});
    CHECK(tracerOf(*effects).pos.x <= 5.0f + 1e-4f);
}

TEST_CASE("effects: a vertical shot has a tracer with a finite start") {
    for (const float height : {500.0f, -500.0f}) {
        const auto effects = shotEffects(glm::vec3(0.0f), {0.0f, 0.0f, height});
        const glm::vec3 start = tracerOf(*effects).pos;
        CHECK(std::isfinite(start.x + start.y + start.z));
        CHECK(glm::length(start) <= kTracerStartOffset);
    }
}

TEST_CASE(
    "effects: a point is drawn nearer to the eye with the same place and size on the screen") {
    const glm::vec3 eye{10.0f, 20.0f, 50.0f};
    const Particle spark{.pos = {200.0f, -40.0f, 70.0f}, .ticksLeft = 1};
    const std::optional<DrawnPoint> point = drawnPoint(spark, eye, 0);
    REQUIRE(point);
    const float before = glm::distance(eye, spark.pos);
    const float after = glm::distance(eye, point->pos);
    CHECK(std::abs(before - after - kPointPull) < 1e-3f);
    CHECK(std::abs(point->scale - (after / before)) < 1e-5f);
    CHECK(glm::dot(glm::normalize(spark.pos - eye), glm::normalize(point->pos - eye)) > 0.99999f);

    CHECK_FALSE(drawnPoint({.pos = eye}, eye, 0)); // a spark that flew into the eye
}

TEST_CASE("effects: a hit at contact range is drawn and a hit on the view player is not") {
    // Slot 0 looks at slot 5, and their boxes touch. The two hits are on the faces of the boxes.
    WorldState state;
    state.players[5].origin = {2.0f * kPlayerMaxs.x, 0.0f, 0.0f};
    const glm::vec3 eye{0.0f, 0.0f, kEyeHeight};
    const float contact = state.players[5].origin.x;
    for (const float face : {contact - kPlayerMaxs.x, contact - kHeadMaxs.x}) {
        CAPTURE(face);
        const std::array<GameEvent, 2> events{{
            {.type = EventType::Damage, .player = 5, .pos = {face, 0.0f, kEyeHeight}},
            {.type = EventType::Damage, .player = 0, .pos = {kHeadMaxs.x, 0.0f, kEyeHeight}},
        }};
        auto effects = std::make_unique<Effects>();
        tickEffects(*effects, events, state);
        for (int tick = 0; tick < kHitFlashTicks; ++tick) {
            CAPTURE(tick);
            REQUIRE(effects->pool.particles().size() == 2U);
            for (const Particle &flash : effects->pool.particles()) {
                const auto point = drawnPoint(flash, eye, 0);
                REQUIRE(point.has_value() == (flash.player == 5));
                if (point) { // the pull grows, but the point stays in front of the eye
                    CHECK(point->pos.x > kNearestPoint - 1e-3f);
                    CHECK(point->scale > 0.0f);
                }
                CHECK(drawnPoint(flash, eye + glm::vec3(0.0f, 100.0f, 0.0f), 3).has_value());
            }
            effects->pool.advance();
        }
    }

    const GameEvent death{.type = EventType::Death, .player = 0};
    auto effects = std::make_unique<Effects>();
    tickEffects(*effects, {&death, 1}, state);
    REQUIRE_FALSE(effects->pool.particles().empty());
    for (const Particle &burst : effects->pool.particles()) {
        CHECK_FALSE(drawnPoint(burst, eye, 0));
    }
}

TEST_CASE("effects: the head of a player that runs at the eye does not hide the hit flash") {
    const float step = MatchConfig{}.move.maxSpeed * kTickSeconds;
    const float hit = 300.0f; // from the eye
    const GameEvent damage{.type = EventType::Damage, .player = 5, .pos = {hit, 0.0f, 0.0f}};
    auto effects = std::make_unique<Effects>();
    tickEffects(*effects, {&damage, 1}, WorldState{});
    for (int tick = 0; tick < kHitFlashTicks; ++tick) {
        CAPTURE(tick);
        REQUIRE(effects->pool.particles().size() == 1U);
        const auto point = drawnPoint(effects->pool.particles()[0], glm::vec3(0.0f), 0);
        REQUIRE(point);
        CHECK(point->pos.x < hit - (static_cast<float>(tick) * step));
        effects->pool.advance();
    }
}

// Decision 556. The hit flash of a player just inside a cloud would come out of it.
TEST_CASE("effects: a cloud hides the points inside and behind it (table: 3 places)") {
    WorldState state;
    const skills::Skill smoke = roster::smoke();
    const float radius = smoke.row().radius;
    const glm::vec3 eye{0.0f};
    const glm::vec3 centre{2.0f * radius, 0.0f, 0.0f};
    state.areas[0] = roster::areaOf(smoke, centre, 0, 1);
    struct Row {
        float beyond; // units behind the near side of the cloud
        bool isDrawn;
    };
    for (const Row &row :
         {Row{-1.0f, true}, Row{1.0f, false}, Row{(2.0f * radius) + 1.0f, false}}) {
        CAPTURE(row.beyond);
        const Particle flash{.pos = {radius + row.beyond, 0.0f, 0.0f},
                             .ticksLeft = 1,
                             .kind = ParticleKind::HitFlash,
                             .player = 5};
        CHECK(drawnPoint(flash, state, eye, 0).has_value() == row.isDrawn);
        CHECK(drawnPoint(flash, WorldState{}, eye, 0).has_value());
    }
}

TEST_CASE("models: the legs rest in MatchEnd") {
    WorldState state;
    state.tick = kStrideTicks / 4;
    PlayerState &runner = state.players[1];
    runner.active = true;
    runner.alive = true;
    runner.grounded = true;
    runner.velocity = {kStrideFullSpeed, 0.0f, 0.0f};
    const auto leftLeg = [](const WorldState &current) {
        const PlayerModels models = playerModels(current, current, 1.0f, 0);
        REQUIRE(models.count == 1);
        return models.models[0].parts[kPartLeftLeg].transform;
    };
    WorldState resting = state;
    resting.players[1].velocity = glm::vec3(0.0f);

    state.phase = MatchPhase::Playing;
    CHECK((leftLeg(state) != leftLeg(resting)));
    state.phase = MatchPhase::MatchEnd;
    CHECK((leftLeg(state) == leftLeg(resting)));
}
