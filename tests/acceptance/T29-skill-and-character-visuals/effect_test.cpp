#include "looks.h"

#include "acceptance/T08-world-rendering-and-camera/scene.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace p341;
using namespace looks;

namespace {

// The particles after one tick with `events`.
std::vector<Particle> particlesOf(const std::vector<GameEvent> &events) {
    const auto effects = std::make_unique<Effects>();
    tickEffects(*effects, events, tenPlayers());
    const auto all = effects->pool.particles();
    return {all.begin(), all.end()};
}

int particleCount(EffectKind kind) {
    switch (kind) {
    case EffectKind::Burst:
        return kSkillBurstParticles;
    case EffectKind::Beam:
        return kSkillBeamParticles;
    case EffectKind::AreaVolume:
    case EffectKind::Tint:
        break;
    }
    return 0;
}

glm::vec3 meanVelocity(const std::vector<Particle> &particles) {
    REQUIRE_FALSE(particles.empty());
    glm::vec3 sum(0.0f);
    for (const Particle &particle : particles) {
        sum += particle.velocity;
    }
    return sum / static_cast<float>(particles.size());
}

// The number of the points on the line from `from` to `to`, evenly spaced with both ends, that have
// no particle at rest.
int emptyPlaces(const std::vector<Particle> &particles, glm::vec3 from, glm::vec3 to) {
    int empty = 0;
    for (int i = 0; i < kSkillBeamParticles; ++i) {
        const float share = static_cast<float>(i) / static_cast<float>(kSkillBeamParticles - 1);
        const glm::vec3 place = glm::mix(from, to, share);
        const bool isTaken =
            std::any_of(particles.begin(), particles.end(), [place](const Particle &particle) {
                return visuals::isNearPlace(particle.pos, place) &&
                       particle.velocity == glm::vec3(0.0f);
            });
        empty += isTaken ? 0 : 1;
    }
    return empty;
}

Area areaOf(std::uint8_t skill, glm::vec3 origin, std::int32_t ticks, int owner) {
    Area area;
    area.origin = origin;
    area.ticksLeft = ticks;
    area.owner = static_cast<std::uint8_t>(owner);
    area.skill = skill;
    return area;
}

std::string text(const AreaVolumes &volumes) {
    REQUIRE(volumes.count >= 0);
    REQUIRE(volumes.count <= kMaxAreas);
    std::string line;
    for (int i = 0; i < volumes.count; ++i) {
        const AreaVolume &volume = volumes.volumes[static_cast<std::size_t>(i)];
        line += "[" + movement::vec(volume.center) + " radius " + movement::num(volume.radius) +
                " colour " + movement::vec(volume.color) + "]";
    }
    return line;
}

std::string expectedVolume(std::uint8_t skill, glm::vec3 origin) {
    const SkillRow row = skills::skillRow(skill);
    return "[" + movement::vec(origin) + " radius " + movement::num(row.radius) + " colour " +
           movement::vec(row.colour) + "]";
}

// The slots whose colour is not the one of their team: "0 5".
std::string tintedSlots(const WorldState &state) {
    std::string slots;
    for (const int slot : scene::activeSlots(state)) {
        if (playerColor(slot, scene::playerOf(state, slot)) != teamColor(teamOf(slot))) {
            slots += (slots.empty() ? "" : " ") + std::to_string(slot);
        }
    }
    return slots;
}

} // namespace

// Criterion R5, the table under "Effects" of plan.md, and the worries "a skill has no effect" and
// "a skill has the wrong colour".
TEST_CASE("effects: a SkillUse gives the particles of its kind in the colour of its skill (table: "
          "each skill)") {
    REQUIRE(kSkillParticleTicks > 1);
    REQUIRE(kSkillBurstParticles > 0);
    REQUIRE(kSkillBeamParticles >= 2);
    std::set<EffectKind> kinds;
    for (const std::uint8_t skill : skillIds()) {
        const SkillRow row = skills::skillRow(skill);
        CAPTURE(int{skill});
        CAPTURE(looks::name(row.effectKind));
        kinds.insert(row.effectKind);

        const std::vector<Particle> particles = particlesOf({skillUse(skill, kFrom, kTo)});
        CHECK(static_cast<int>(particles.size()) == particleCount(row.effectKind));
        int wrong = 0;
        int hiddenFromUser = 0;
        for (const Particle &particle : particles) {
            const bool isRight =
                particle.kind == ParticleKind::Skill && particle.color == row.colour &&
                particle.ticksLeft == kSkillParticleTicks && particle.player == kNone;
            wrong += isRight ? 0 : 1;
            const glm::vec3 eye = particle.pos + glm::vec3(0.0f, 0.0f, 4.0f * kNearestPoint);
            hiddenFromUser += drawnPoint(particle, eye, kViewer) ? 0 : 1;
        }
        CHECK(wrong == 0);
        CHECK(hiddenFromUser == 0); // slot 0 used the skill

        if (row.effectKind == EffectKind::Beam) {
            CHECK(emptyPlaces(particles, kFrom, kTo) == 0);
            // Both ends at one point.
            CHECK(emptyPlaces(particlesOf({skillUse(skill, kFrom, kFrom)}), kFrom, kFrom) == 0);
        }
        if (row.effectKind == EffectKind::Burst) {
            const bool isAtUser =
                std::all_of(particles.begin(), particles.end(), [](const Particle &particle) {
                    return visuals::isNearPlace(particle.pos, kFrom);
                });
            CHECK(isAtUser);
        }
    }
    CHECK(kinds.size() == 4U); // the skills of Bolt and Mast use all four

    for (const std::uint8_t skill : unknownSkills()) {
        CAPTURE(int{skill});
        CHECK(particlesOf({skillUse(skill, kFrom, kTo)}).empty());
    }
}

// Criterion R5, the velocities of a burst. One way alone could be chance, so the target point goes
// to both sides on each axis.
TEST_CASE("effects: a burst flies to all sides and with a target point toward it on average "
          "(table: each burst skill in 6 directions)") {
    const std::vector<glm::vec3> ways = {{1.0f, 0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f},
                                         {0.0f, 1.0f, 0.0f}, {0.0f, -1.0f, 0.0f},
                                         {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, -1.0f}};
    int bursts = 0;
    for (const std::uint8_t skill : skillIds()) {
        if (skills::skillRow(skill).effectKind != EffectKind::Burst) {
            continue;
        }
        CAPTURE(int{skill});
        ++bursts;
        const std::vector<Particle> still = particlesOf({skillUse(skill, kFrom, kFrom)});
        REQUIRE_FALSE(still.empty());
        for (const glm::vec3 way : ways) {
            CAPTURE(movement::vec(way));
            const bool reachesSide =
                std::any_of(still.begin(), still.end(), [way](const Particle &particle) {
                    return glm::dot(particle.velocity, way) > 0.0f;
                });
            CHECK(reachesSide);
            const std::vector<Particle> pushed =
                particlesOf({skillUse(skill, kFrom, kFrom + way * 300.0f)});
            CHECK(glm::dot(meanVelocity(pushed), way) > 0.0f);
        }
    }
    CHECK(bursts > 0);
}

TEST_CASE("effects: skill particles leave the pool after kSkillParticleTicks") {
    const auto effects = std::make_unique<Effects>();
    const WorldState state = tenPlayers();
    const std::vector<GameEvent> events = {skillUse(skills::shove().id(), kFrom, kTo),
                                           skillUse(skills::mend().id(), kFrom, kTo)};
    const int all = particleCount(skills::shove().row().effectKind) +
                    particleCount(skills::mend().row().effectKind);
    REQUIRE(all > 0);
    tickEffects(*effects, events, state);
    for (std::int32_t tick = 0; tick <= kSkillParticleTicks; ++tick) {
        CAPTURE(tick);
        const int count = static_cast<int>(effects->pool.particles().size());
        CHECK(count == (tick < kSkillParticleTicks ? all : 0));
        tickEffects(*effects, {}, state);
    }
}

// Criterion R6, and the worry "a skill has no effect". Bots use no skill before T30, so this is the
// only automatic look at a real use.
TEST_CASE("use: each skill shows the effect of its kind and nothing of another kind (table: 6 "
          "skills)") {
    for (const skills::Skill &skill : skills::allSkills()) {
        CAPTURE(skill.name);
        const SkillRow row = skill.row();
        CAPTURE(looks::name(row.effectKind));
        skills::SkillWorld round(skill);
        World &world = round.world;
        REQUIRE(tintedSlots(world.state()) == "");
        REQUIRE(areaVolumes(world.state()).count == 0);

        skills::useSkill(world, skill);

        const GameEvent use = shots::theEvent(world, EventType::SkillUse);
        const auto effects = std::make_unique<Effects>();
        tickEffects(*effects, world.events(), world.state());
        const std::vector<Particle> particles =
            visuals::ofKind(effects->pool.particles(), ParticleKind::Skill);
        CHECK(static_cast<int>(particles.size()) == particleCount(row.effectKind));
        if (row.effectKind == EffectKind::Beam) {
            const glm::vec3 user = scene::playerOf(world.state(), skills::kUser).origin;
            const glm::vec3 target = scene::playerOf(world.state(), skills::kTeammate).origin;
            CHECK(emptyPlaces(particles, user, target) == 0);
        }
        if (row.effectKind == EffectKind::Burst && use.pos2 != use.pos) {
            CHECK(glm::dot(meanVelocity(particles), use.pos2 - use.pos) > 0.0f);
        }
        const bool isArea = row.effectKind == EffectKind::AreaVolume;
        CHECK(::text(areaVolumes(world.state())) ==
              (isArea ? expectedVolume(skill.id(), use.pos2) : ""));
        const bool isTint = row.effectKind == EffectKind::Tint;
        CHECK(tintedSlots(world.state()) == (isTint ? std::to_string(skills::kUser) : ""));
    }
}

// Criteria R3 and R7: what lasts is there for exactly the ticks of the effect.
TEST_CASE("use: an area volume and a tint last exactly durationTicks (table: Slow field and Guard "
          "and Float)") {
    for (const skills::Skill &skill :
         {skills::slowField(), skills::guard(), skills::floatSkill()}) {
        CAPTURE(skill.name);
        const SkillRow row = skill.row();
        REQUIRE(row.durationTicks > 0);
        skills::SkillWorld round(skill);
        World &world = round.world;
        skills::useSkill(world, skill);
        players::BrokenTicks wrong;
        for (std::int32_t tick = 0; tick <= row.durationTicks + 1; ++tick) {
            const bool isShown = row.effectKind == EffectKind::AreaVolume
                                     ? areaVolumes(world.state()).count == 1
                                     : tintedSlots(world.state()) != "";
            wrong.add(tick, isShown != (tick < row.durationTicks));
            players::advance(world);
        }
        CAPTURE(wrong.firstTick);
        CHECK(wrong.count == 0);
    }
}

// Criterion R7 (PLAN 10: area volumes come from the active skill effects in WorldState).
TEST_CASE("area volumes: each active area of an area skill gives its place and radius and colour "
          "in order (table: no area and 7 places and a full array)") {
    const std::uint8_t field = skills::slowField().id();
    REQUIRE(skills::slowField().row().effectKind == EffectKind::AreaVolume);
    REQUIRE(skills::slowField().row().radius > 0.0f);
    WorldState state = tenPlayers();
    CHECK(::text(areaVolumes(state)) == "");

    const glm::vec3 a{10.0f, 20.0f, 30.0f};
    const glm::vec3 b{-400.0f, 5.0f, 0.0f};
    const glm::vec3 c{700.0f, -80.0f, 12.0f};
    const glm::vec3 hidden{1.0f, 1.0f, 1.0f};
    state.areas[1] = areaOf(field, a, 1, 0);
    state.areas[2] = areaOf(field, hidden, 0, 0); // its time is over
    state.areas[3] = areaOf(unknownSkills()[0], hidden, 9, 0);
    state.areas[4] = areaOf(kNone, hidden, 9, 0);
    state.areas[5] = areaOf(skills::dash().id(), hidden, 9, 0); // another kind
    state.areas[6] = areaOf(field, b, 600, 5);
    state.areas.back() = areaOf(field, c, 9, 9);
    CHECK(::text(areaVolumes(state)) ==
          expectedVolume(field, a) + expectedVolume(field, b) + expectedVolume(field, c));

    std::string all;
    for (std::size_t i = 0; i < state.areas.size(); ++i) {
        const glm::vec3 origin(static_cast<float>(i), 0.0f, 0.0f);
        state.areas[i] = areaOf(field, origin, 5, 0);
        all += expectedVolume(field, origin);
    }
    CHECK(::text(areaVolumes(state)) == all);
}
