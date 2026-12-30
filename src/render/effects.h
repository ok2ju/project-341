#pragma once

#include "core/pcg32.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/world_state.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace p341 {

// The effects of a fight (PLAN 10): tracers, sparks, explosions, the hit flash, the death burst,
// and the burst and the beam of a skill. Each one starts from a GameEvent and lives a number of
// ticks. The areas and the projectiles last, so they come from the state. No function here needs a
// window or OpenGL.

inline constexpr int kMaxParticles = 4096; // PLAN 10

enum class ParticleKind : uint8_t { Tracer, Spark, HitFlash, DeathBurst, Skill, Explosion };

struct Particle {
    glm::vec3 pos{0.0f};      // Tracer: the start of the line
    glm::vec3 pos2{0.0f};     // Tracer: the end of the line. Not used by the other kinds
    glm::vec3 velocity{0.0f}; // units per second. A tracer does not move
    glm::vec3 color{1.0f};
    int32_t ticksLeft = 0; // the particle leaves the pool when this reaches 0
    ParticleKind kind = ParticleKind::Spark;
    uint8_t player = kNone; // HitFlash and DeathBurst: the slot of the victim
};

// The living particles, in a fixed array, so no call allocates memory.
class ParticlePool {
  public:
    // Drops the particle and returns false when the pool already holds kMaxParticles.
    bool add(const Particle &particle);

    // One tick: every particle moves, and those whose time is over leave the pool.
    void advance();

    // In no fixed order. Valid until the next call of `add` or `advance`.
    std::span<const Particle> particles() const { return {list.data(), count}; }

  private:
    std::array<Particle, kMaxParticles> list{};
    std::size_t count = 0;
};

// How long each kind lives, in ticks [tune].
inline constexpr int32_t kTracerTicks = 6;
inline constexpr int32_t kSparkTicks = 40;
inline constexpr int32_t kHitFlashTicks = 12;
inline constexpr int32_t kDeathBurstTicks = 75;
inline constexpr int32_t kSkillParticleTicks = 50;
inline constexpr int32_t kExplosionTicks = 30;

inline constexpr int kSparksPerImpact = 6;      // [tune]
inline constexpr int kDeathBurstParticles = 40; // [tune]
inline constexpr int kSkillBurstParticles = 60; // [tune]
inline constexpr int kSkillBeamParticles = 48;  // [tune], 2 or more
inline constexpr int kExplosionParticles = 60;  // [tune]

// A tracer starts at the muzzle and not at the eye, or the shooter would see its own tracer as a
// dot. The muzzle is at most this far from the eye, in units [tune].
inline constexpr float kTracerStartOffset = 21.0f;

inline constexpr uint64_t kEffectsSeed = 341; // any fixed number will do

struct Effects {
    ParticlePool pool;
    Pcg32 rng = pcg32Seed(kEffectsSeed, 0); // the places and directions of the particles
};

// One tick of the effects: the particles age, then each event adds its own. `events` are those of
// the tick that made `state`. From the state it reads only where the victim of a Death stands.
void tickEffects(Effects &effects, std::span<const GameEvent> events, const WorldState &state);

// An area of a skill: a sphere, or a strip when `way` is not zero.
struct AreaVolume {
    glm::vec3 center{0.0f}; // of a strip: its start
    float radius = 0.0f;
    glm::vec3 color{1.0f};
    bool isOpaque = false; // a vision cloud. Every other area is translucent
    glm::vec3 way{0.0f};   // of a strip, from its start to its far end
};

struct AreaVolumes {
    std::array<AreaVolume, kMaxAreas> volumes{}; // the first `count` are used
    int count = 0;
};

// The active areas whose skill has the kind AreaVolume, in the order of `WorldState::areas`.
AreaVolumes areaVolumes(const WorldState &state);

// For a strip: the transform of the box from (0, 0, 0) to (1, 1, 1) to its volume.
glm::mat4 stripTransform(const AreaVolume &volume);

// The colour that fills the whole view when `eye` is inside a vision cloud. Empty when it is not.
std::optional<glm::vec3> cloudColorAt(const WorldState &state, glm::vec3 eye);

inline constexpr float kProjectileSize = 6.0f;   // [tune], the side of its box, in units
inline constexpr float kProjectileTrail = 40.0f; // [tune], the length of the line behind it

struct ProjectileShape {
    glm::vec3 pos{0.0f};
    glm::vec3 trailEnd{0.0f}; // behind `pos` on its way
};

struct ProjectileShapes {
    std::array<ProjectileShape, kMaxProjectiles> shapes{}; // the first `count` are used
    int count = 0;
};

// The active projectiles in the order of the array, blended between the two states by `alpha`. One
// whose place did not hold it in `previous` is drawn where it is in `current`: otherwise a new one
// would fly in from the last user of the place.
ProjectileShapes projectileShapes(const WorldState &previous, const WorldState &current,
                                  float alpha);

// A particle nearer to the eye than this is not drawn, in units [tune]. A spark that flies into the
// eye would cover the screen.
inline constexpr float kNearestPoint = 8.0f;
// How far a particle that is drawn as a point moves toward the eye, in units [tune].
inline constexpr float kPointPull = 6.0f;
// What a hit flash adds to that on each tick of its life [tune]: the way of a player at full speed.
inline constexpr float kHitFlashPullPerTick = 2.6f;

struct DrawnPoint {
    glm::vec3 pos{0.0f};
    float scale = 1.0f; // of the size of the particle
};

// How to draw a particle that is a point. A point has one depth, and a hit flash lies on the face
// of the head box, so the head would hide a part of it, and all of it when the victim runs at the
// eye. So the point moves toward the eye and shrinks, which keeps its place and its size on the
// screen. Empty when it is nearer than kNearestPoint, and for the hit flash and the death burst of
// `viewSlot`: they are around the eye.
std::optional<DrawnPoint> drawnPoint(const Particle &particle, glm::vec3 eye, int viewSlot);

// The same, and empty for a particle inside or behind a vision cloud of `state`. The move toward
// the eye would take it out of the cloud.
std::optional<DrawnPoint> drawnPoint(const Particle &particle, const WorldState &state,
                                     glm::vec3 eye, int viewSlot);

} // namespace p341
