#include "render/effects.h"

#include "render/models.h"
#include "sim/limits.h"
#include "sim/skill.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace p341 {

namespace {

// The muzzle of `weaponView` from the eye, in units along the shot, to the right and down. Its
// length is at most kTracerStartOffset.
constexpr float kMuzzleForward = 20.0f;
constexpr float kMuzzleRight = 3.8f;
constexpr float kMuzzleDown = 3.2f;

// Units per second [tune].
constexpr float kSparkSpeed = 90.0f;
constexpr float kDeathBurstSpeed = 110.0f;
constexpr float kSkillBurstSpeed = 150.0f;
constexpr float kSkillPushSpeed = 300.0f; // toward the target point

constexpr glm::vec3 kTracerColor{1.0f, 0.90f, 0.55f};
constexpr glm::vec3 kSparkColor{1.0f, 0.75f, 0.30f};
constexpr glm::vec3 kHitFlashColor{1.0f, 1.0f, 1.0f};

// A point in the box from (0, 0, 0) to (1, 1, 1).
glm::vec3 randomPoint(Pcg32 &rng) {
    const float x = pcg32Unit(rng);
    const float y = pcg32Unit(rng);
    const float z = pcg32Unit(rng);
    return {x, y, z};
}

// Each part from -1 to 1.
glm::vec3 randomDirection(Pcg32 &rng) {
    return glm::mix(glm::vec3(-1.0f), glm::vec3(1.0f), randomPoint(rng));
}

// Where the tracer of a shot from `eye` along the unit vector `forward` starts.
glm::vec3 tracerStart(glm::vec3 eye, glm::vec3 forward, float length) {
    constexpr float kVertical = 0.9999f; // from here on the cross product has no useful direction
    const glm::vec3 side =
        std::abs(forward.z) < kVertical ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
    const glm::vec3 right = glm::normalize(glm::cross(forward, side));
    const glm::vec3 up = glm::cross(right, forward);
    return eye + (forward * std::min(kMuzzleForward, length)) + (right * kMuzzleRight) -
           (up * kMuzzleDown);
}

// `Impact` has no surface normal, so the sparks fly back to the shooter.
void addImpact(Effects &effects, const GameEvent &event) {
    glm::vec3 forward(0.0f); // an impact with no path has no direction
    if (event.pos != event.pos2) {
        const float length = glm::distance(event.pos, event.pos2);
        forward = (event.pos2 - event.pos) / length;
        effects.pool.add({
            .pos = tracerStart(event.pos, forward, length),
            .pos2 = event.pos2,
            .color = kTracerColor,
            .ticksLeft = kTracerTicks,
            .kind = ParticleKind::Tracer,
        });
    }
    if (event.other != kNone) {
        return; // a player gives no sparks
    }
    for (int index = 0; index < kSparksPerImpact; ++index) {
        effects.pool.add({
            .pos = event.pos2,
            .velocity = (randomDirection(effects.rng) - forward) * kSparkSpeed,
            .color = kSparkColor,
            .ticksLeft = kSparkTicks,
            .kind = ParticleKind::Spark,
        });
    }
}

// `Death` has no place, so the burst fills the box of the victim, which keeps its origin.
void addDeathBurst(Effects &effects, int victim, const PlayerState &player) {
    const glm::vec3 mins = player.origin + kPlayerMins;
    const glm::vec3 size = playerMaxs(player.crouched) - kPlayerMins;
    for (int index = 0; index < kDeathBurstParticles; ++index) {
        effects.pool.add({
            .pos = mins + (size * randomPoint(effects.rng)),
            .velocity = randomDirection(effects.rng) * kDeathBurstSpeed,
            .color = teamColor(teamOf(victim)),
            .ticksLeft = kDeathBurstTicks,
            .kind = ParticleKind::DeathBurst,
            .player = static_cast<uint8_t>(victim),
        });
    }
}

// Rays to all sides from the user, pushed toward the target point when the skill has one.
void addSkillBurst(Effects &effects, const GameEvent &event, glm::vec3 color) {
    glm::vec3 push(0.0f);
    if (event.pos != event.pos2) {
        push = glm::normalize(event.pos2 - event.pos) * kSkillPushSpeed;
    }
    for (int index = 0; index < kSkillBurstParticles; ++index) {
        effects.pool.add({
            .pos = event.pos,
            .velocity = (randomDirection(effects.rng) * kSkillBurstSpeed) + push,
            .color = color,
            .ticksLeft = kSkillParticleTicks,
            .kind = ParticleKind::Skill,
        });
    }
}

// A row of points at rest from the user to the target point, both ends included.
void addSkillBeam(Effects &effects, const GameEvent &event, glm::vec3 color) {
    static_assert(kSkillBeamParticles >= 2);
    for (int index = 0; index < kSkillBeamParticles; ++index) {
        const float share = static_cast<float>(index) / static_cast<float>(kSkillBeamParticles - 1);
        effects.pool.add({
            .pos = glm::mix(event.pos, event.pos2, share),
            .color = color,
            .ticksLeft = kSkillParticleTicks,
            .kind = ParticleKind::Skill,
        });
    }
}

// The user sees its own effect, so the particles name no player.
void addSkillUse(Effects &effects, const GameEvent &event) {
    const std::span<const SkillRow> skills = skillTable();
    if (event.param >= skills.size()) {
        return;
    }
    const SkillRow &row = skills[event.param];
    switch (row.effectKind) {
    case EffectKind::Burst:
        addSkillBurst(effects, event, row.colour);
        break;
    case EffectKind::Beam:
        addSkillBeam(effects, event, row.colour);
        break;
    case EffectKind::AreaVolume: // `areaVolumes` gives it from the state
    case EffectKind::Tint:       // `playerColor` gives it from the state
        break;
    }
}

} // namespace

bool ParticlePool::add(const Particle &particle) {
    if (count == list.size()) {
        return false;
    }
    list[count] = particle;
    ++count;
    return true;
}

void ParticlePool::advance() {
    std::size_t kept = 0;
    for (std::size_t index = 0; index < count; ++index) {
        Particle particle = list[index];
        --particle.ticksLeft;
        if (particle.ticksLeft <= 0) {
            continue;
        }
        if (particle.kind != ParticleKind::Tracer) {
            particle.pos += particle.velocity * kTickSeconds;
        }
        list[kept] = particle;
        ++kept;
    }
    count = kept;
}

void tickEffects(Effects &effects, std::span<const GameEvent> events, const WorldState &state) {
    effects.pool.advance();
    for (const GameEvent &event : events) {
        switch (event.type) {
        case EventType::Impact:
            addImpact(effects, event);
            break;
        case EventType::Damage:
            effects.pool.add({
                .pos = event.pos,
                .color = kHitFlashColor,
                .ticksLeft = kHitFlashTicks,
                .kind = ParticleKind::HitFlash,
                .player = event.player,
            });
            break;
        case EventType::Death:
            addDeathBurst(effects, event.player, state.players[event.player]);
            break;
        case EventType::SkillUse:
            addSkillUse(effects, event);
            break;
        default:
            break;
        }
    }
}

AreaVolumes areaVolumes(const WorldState &state) {
    const std::span<const SkillRow> skills = skillTable();
    AreaVolumes result;
    for (const Area &area : state.areas) {
        if (area.ticksLeft <= 0 || area.skill >= skills.size() ||
            skills[area.skill].effectKind != EffectKind::AreaVolume) {
            continue;
        }
        result.volumes[static_cast<std::size_t>(result.count)] = {
            .center = area.origin,
            .radius = skills[area.skill].radius,
            .color = skills[area.skill].colour,
        };
        ++result.count;
    }
    return result;
}

std::optional<DrawnPoint> drawnPoint(const Particle &particle, glm::vec3 eye, int viewSlot) {
    const float distance = glm::distance(particle.pos, eye);
    if (int{particle.player} == viewSlot || distance < kNearestPoint) {
        return std::nullopt;
    }
    float pull = kPointPull;
    if (particle.kind == ParticleKind::HitFlash) {
        pull += static_cast<float>(kHitFlashTicks - particle.ticksLeft) * kHitFlashPullPerTick;
    }
    const float scale = std::max(distance - pull, kNearestPoint) / distance;
    return DrawnPoint{.pos = glm::mix(eye, particle.pos, scale), .scale = scale};
}

} // namespace p341
