#include "render/effects.h"

#include "render/models.h"
#include "sim/limits.h"
#include "sim/skill.h"
#include "sim/weapon.h"

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace p341 {

namespace {

// The muzzle of the weapon in the view, `kMuzzlePoint` of render/looks.h, from the eye, in units
// along the shot, to the right and down. Its length is at most kTracerStartOffset.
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
constexpr glm::vec3 kExplosionColor{1.0f, 0.55f, 0.20f};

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

// A direction of the length 1, with the same chance for each.
glm::vec3 randomUnit(Pcg32 &rng) {
    const float up = glm::mix(-1.0f, 1.0f, pcg32Unit(rng));
    const float angle = glm::two_pi<float>() * pcg32Unit(rng);
    const float side = std::sqrt(1.0f - (up * up));
    return {side * std::cos(angle), side * std::sin(angle), up};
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

// All particles have the same speed, so the last place of each shows how far the splash reaches.
void addExplosion(Effects &effects, glm::vec3 point, float splashRadius) {
    // A particle leaves the pool on its last tick and does not move then.
    constexpr float kFlightSeconds = static_cast<float>(kExplosionTicks - 1) * kTickSeconds;
    for (int index = 0; index < kExplosionParticles; ++index) {
        effects.pool.add({
            .pos = point,
            .velocity = randomUnit(effects.rng) * (splashRadius / kFlightSeconds),
            .color = kExplosionColor,
            .ticksLeft = kExplosionTicks,
            .kind = ParticleKind::Explosion,
        });
    }
}

// The tracer of a shot, then an explosion for a weapon with splash or sparks on the map. A beam has
// no sparks, because it hits on every tick. `Impact` has no surface normal, so the sparks fly back
// to the shooter.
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
    const std::span<const WeaponRow> weapons = weaponTable();
    if (event.param < weapons.size()) {
        const WeaponRow &row = weapons[event.param];
        if (row.splashRadius > 0.0f) {
            addExplosion(effects, event.pos2, row.splashRadius);
            return;
        }
        if (row.kind == WeaponKind::Beam) {
            return;
        }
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
            .isOpaque = skills[area.skill].effect == SkillEffect::VisionCloud,
            .way = area.way,
        };
        ++result.count;
    }
    return result;
}

glm::mat4 stripTransform(const AreaVolume &volume) {
    const float width = 2.0f * volume.radius;
    const glm::vec3 up(0.0f, 0.0f, 1.0f);
    const glm::vec3 left = glm::normalize(glm::cross(up, volume.way));
    const glm::vec3 corner = volume.center - ((left + up) * volume.radius);
    return {
        glm::vec4(volume.way, 0.0f),
        glm::vec4(left * width, 0.0f),
        glm::vec4(up * width, 0.0f),
        glm::vec4(corner, 1.0f),
    };
}

std::optional<glm::vec3> cloudColorAt(const WorldState &state, glm::vec3 eye) {
    const AreaVolumes areas = areaVolumes(state);
    for (int index = 0; index < areas.count; ++index) {
        const AreaVolume &area = areas.volumes[static_cast<std::size_t>(index)];
        if (area.isOpaque && glm::distance(area.center, eye) <= area.radius) {
            return area.color;
        }
    }
    return std::nullopt;
}

ProjectileShapes projectileShapes(const WorldState &previous, const WorldState &current,
                                  float alpha) {
    ProjectileShapes result;
    for (std::size_t place = 0; place < current.projectiles.size(); ++place) {
        const Projectile &now = current.projectiles[place];
        const Projectile &before = previous.projectiles[place];
        if (now.ticksLeft == 0) {
            continue;
        }
        const bool isSame = before.ticksLeft == now.ticksLeft + 1;
        const glm::vec3 pos = isSame ? glm::mix(before.origin, now.origin, alpha) : now.origin;
        result.shapes[static_cast<std::size_t>(result.count)] = {
            .pos = pos,
            .trailEnd = pos - (glm::normalize(now.velocity) * kProjectileTrail),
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

std::optional<DrawnPoint> drawnPoint(const Particle &particle, const WorldState &state,
                                     glm::vec3 eye, int viewSlot) {
    if (isCloudBetween(state, eye, particle.pos)) {
        return std::nullopt;
    }
    return drawnPoint(particle, eye, viewSlot);
}

} // namespace p341
