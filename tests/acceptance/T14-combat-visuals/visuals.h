#pragma once

// Helpers for the tests of T14: the corners of a box, the check of the place of a player model, and
// the particles of a pool by kind. The maps, the player helpers, the state helpers, the shot
// helpers and the weapon helpers come from the locked folders of T06, T07, T08, T12 and T13
// (plan.md, Interface).

#include <doctest/doctest.h>

#include "render/camera.h"
#include "render/effects.h"
#include "render/models.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/trace.h"
#include "sim/view.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "acceptance/T06-player-movement/fixture_maps.h"
#include "acceptance/T07-player-collision/players.h"
#include "acceptance/T08-world-rendering-and-camera/scene.h"
#include "acceptance/T12-base-weapon-and-damage/shots.h"
#include "acceptance/T13-spread-recoil-and-reload/weapons.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <ostream>
#include <span>
#include <string>
#include <vector>

namespace visuals {

// The tolerances of plan.md: for a point in units, and for an angle in degrees. Colours are exact.
inline constexpr float kPlaceTolerance = 1e-3f;
inline constexpr float kDegreeTolerance = 1e-4f;

inline std::string text(glm::vec3 v) { return "(" + movement::vec(v) + ")"; }

inline bool isNearPlace(glm::vec3 point, glm::vec3 expected) {
    return glm::distance(point, expected) <= kPlaceTolerance;
}

// --- Boxes ---------------------------------------------------------------------------------------

using Corners = std::array<glm::vec3, 8>;

// The 8 corners of the box `mins` to `maxs`.
inline Corners boxCorners(glm::vec3 mins, glm::vec3 maxs) {
    Corners corners{};
    for (std::size_t i = 0; i < corners.size(); ++i) {
        corners[i] = {(i & 1U) != 0U ? maxs.x : mins.x, (i & 2U) != 0U ? maxs.y : mins.y,
                      (i & 4U) != 0U ? maxs.z : mins.z};
    }
    return corners;
}

inline glm::vec3 lowest(const Corners &corners) {
    glm::vec3 low = corners[0];
    for (const glm::vec3 corner : corners) {
        low = glm::min(low, corner);
    }
    return low;
}

inline glm::vec3 highest(const Corners &corners) {
    glm::vec3 high = corners[0];
    for (const glm::vec3 corner : corners) {
        high = glm::max(high, corner);
    }
    return high;
}

// Inside the box `mins` to `maxs`, or at most `kPlaceTolerance` outside it.
inline bool isInside(glm::vec3 point, glm::vec3 mins, glm::vec3 maxs) {
    return glm::all(glm::greaterThanEqual(point, mins - kPlaceTolerance)) &&
           glm::all(glm::lessThanEqual(point, maxs + kPlaceTolerance));
}

// True when the two lists hold the same 8 points, in any order.
inline bool samePoints(const Corners &a, const Corners &b) {
    const auto holds = [](const Corners &list, glm::vec3 point) {
        return std::any_of(list.begin(), list.end(),
                           [point](glm::vec3 other) { return isNearPlace(point, other); });
    };
    return std::all_of(a.begin(), a.end(), [&](glm::vec3 point) { return holds(b, point); }) &&
           std::all_of(b.begin(), b.end(), [&](glm::vec3 point) { return holds(a, point); });
}

// --- Models --------------------------------------------------------------------------------------

// The slots of the models in the order of the list, as text: "1 2 4". Empty for no model.
inline std::string slotText(const p341::PlayerModels &models) {
    REQUIRE(models.count >= 0);
    REQUIRE(models.count <= p341::kMaxPlayers);
    std::string slots;
    for (int i = 0; i < models.count; ++i) {
        slots += slots.empty() ? "" : " ";
        slots += std::to_string(int{models.models[static_cast<std::size_t>(i)].slot});
    }
    return slots;
}

// The model of `slot`. The test stops when the list has none.
inline p341::PlayerModel modelOf(const p341::PlayerModels &models, int slot) {
    const std::string slots = slotText(models);
    const p341::PlayerModel *found = nullptr;
    for (int i = 0; i < models.count; ++i) {
        const p341::PlayerModel &model = models.models[static_cast<std::size_t>(i)];
        if (int{model.slot} == slot) {
            found = &model;
        }
    }
    CAPTURE(slot);
    CAPTURE(slots); // the slots that have a model
    REQUIRE(found != nullptr);
    return *found;
}

// The transform of `model` puts a player that looks along +X with its origin at (0, 0, 0) on
// `origin` with the yaw `yaw`: +X goes forward, +Y to the left and +Z up, each with the length 1.
inline void checkPlace(const p341::PlayerModel &model, glm::vec3 origin, float yaw) {
    const auto placed = [&model](glm::vec3 point) {
        return glm::vec3(model.transform * glm::vec4(point, 1.0f));
    };
    const auto check = [&](const char *name, glm::vec3 point, glm::vec3 expected) {
        const std::string place =
            std::string(name) + " is at " + text(placed(point)) + ", expected " + text(expected);
        CAPTURE(place);
        CHECK(isNearPlace(placed(point), expected));
    };
    check("the origin", glm::vec3(0.0f), origin);
    check("+X", {1.0f, 0.0f, 0.0f}, origin + p341::viewForward(yaw, 0.0f));
    check("+Y", {0.0f, 1.0f, 0.0f}, origin - p341::viewRight(yaw));
    check("+Z", {0.0f, 0.0f, 1.0f}, origin + glm::vec3(0.0f, 0.0f, 1.0f));
}

// --- Particles -----------------------------------------------------------------------------------

inline const char *kindName(p341::ParticleKind kind) {
    switch (kind) {
    case p341::ParticleKind::Tracer:
        return "Tracer";
    case p341::ParticleKind::Spark:
        return "Spark";
    case p341::ParticleKind::HitFlash:
        return "HitFlash";
    case p341::ParticleKind::DeathBurst:
        return "DeathBurst";
    case p341::ParticleKind::Skill:
        return "Skill";
    case p341::ParticleKind::Explosion:
        return "Explosion";
    }
    return "?";
}

inline std::vector<p341::Particle> ofKind(std::span<const p341::Particle> particles,
                                          p341::ParticleKind kind) {
    std::vector<p341::Particle> found;
    for (const p341::Particle &particle : particles) {
        if (particle.kind == kind) {
            found.push_back(particle);
        }
    }
    return found;
}

// How many particles of each kind a pool holds.
struct KindCounts {
    int tracers = 0;
    int sparks = 0;
    int hitFlashes = 0;
    int deathBursts = 0;

    bool operator==(const KindCounts &) const = default;
};

// doctest prints the counts as "1 Tracer, 6 Spark, 0 HitFlash, 0 DeathBurst" in a failed check.
inline std::ostream &operator<<(std::ostream &out, const KindCounts &counts) {
    return out << counts.tracers << " Tracer, " << counts.sparks << " Spark, " << counts.hitFlashes
               << " HitFlash, " << counts.deathBursts << " DeathBurst";
}

inline KindCounts kindCounts(const p341::ParticlePool &pool) {
    const std::span<const p341::Particle> particles = pool.particles();
    const auto count = [particles](p341::ParticleKind kind) {
        return static_cast<int>(ofKind(particles, kind).size());
    };
    return {count(p341::ParticleKind::Tracer), count(p341::ParticleKind::Spark),
            count(p341::ParticleKind::HitFlash), count(p341::ParticleKind::DeathBurst)};
}

// Every field has the same value.
inline bool sameParticle(const p341::Particle &a, const p341::Particle &b) {
    return a.pos == b.pos && a.pos2 == b.pos2 && a.velocity == b.velocity && a.color == b.color &&
           a.ticksLeft == b.ticksLeft && a.kind == b.kind;
}

} // namespace visuals
