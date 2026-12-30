#include "sim/projectile.h"

#include "sim/limits.h"
#include "sim/skill.h"
#include "sim/trace.h"
#include "sim/weapon.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cstddef>

namespace p341 {

namespace {

constexpr glm::vec3 kUp{0.0f, 0.0f, 1.0f};
constexpr float kHalf = 0.5f;

glm::vec3 unitOr(glm::vec3 v, glm::vec3 fallback) {
    const float length = glm::length(v);
    return length > 0.0f ? v / length : fallback;
}

// True when a ray from `point` meets no brush on its way to the origin or to one of the 8 corners
// of the player box. Neither players nor clouds stop splash.
bool isExposed(const MapData &map, glm::vec3 point, const PlayerState &player) {
    const auto isFree = [&](glm::vec3 to) {
        return traceBox(map, point, to, glm::vec3(0.0f), glm::vec3(0.0f)).fraction == 1.0f;
    };
    if (isFree(player.origin)) {
        return true;
    }
    const glm::vec3 low = player.origin + kPlayerMins;
    const glm::vec3 high = player.origin + playerMaxs(player.crouched);
    for (const float x : {low.x, high.x}) {
        for (const float y : {low.y, high.y}) {
            for (const float z : {low.z, high.z}) {
                if (isFree({x, y, z})) {
                    return true;
                }
            }
        }
    }
    return false;
}

// The splash around `point` on every living enemy of the owner but `direct`, and on the owner.
void splash(const MapData &map, uint8_t owner, uint8_t weapon, glm::vec3 point, uint8_t direct,
            WorldState &state, EventList &events) {
    const WeaponRow &row = weaponTable()[weapon];
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        const PlayerState &player = state.players[static_cast<std::size_t>(slot)];
        const bool isTarget = slot == int{owner} || teamOf(slot) != teamOf(owner);
        if (!player.active || !player.alive || !isTarget || slot == int{direct}) {
            continue;
        }
        const glm::vec3 nearest = glm::clamp(point, player.origin + kPlayerMins,
                                             player.origin + playerMaxs(player.crouched));
        const int32_t damage = splashDamage(row, glm::distance(point, nearest));
        if (damage == 0 || !isExposed(map, point, player)) {
            continue;
        }
        damagePlayer(
            {
                .attacker = owner,
                .victim = static_cast<uint8_t>(slot),
                .weapon = weapon,
                .damage = damage,
                .pos = nearest,
                .direction = unitOr(player.origin + (kUp * kPushHeight) - point, kUp),
            },
            state, events);
    }
}

// The end of a projectile that flew along `direction`: the direct hit, then the splash. After the
// round it does no harm.
void impact(const MapData &map, uint8_t owner, uint8_t weapon, const ShotTrace &shot,
            glm::vec3 direction, WorldState &state, EventList &events) {
    const glm::vec3 point = shot.trace.end;
    events.push({
        .type = EventType::Impact,
        .player = owner,
        .other = shot.player,
        .param = weapon,
        .pos = point,
        .pos2 = point,
    });
    if (state.phase != MatchPhase::Playing) {
        return;
    }
    if (shot.player != kNone) {
        damagePlayer(
            {
                .attacker = owner,
                .victim = shot.player,
                .weapon = weapon,
                .zone = shot.zone,
                .damage = traceDamage(weaponTable()[weapon], 0.0f, shot.zone), // no falloff
                .pos = point,
                .direction = direction,
            },
            state, events);
    }
    splash(map, owner, weapon, point, shot.player, state, events);
}

bool isHit(const ShotTrace &shot) { return shot.player != kNone || shot.trace.brush >= 0; }

} // namespace

bool hasFreeProjectile(const WorldState &state) {
    return std::ranges::any_of(
        state.projectiles, [](const Projectile &projectile) { return projectile.ticksLeft == 0; });
}

void launchProjectile(const MapData &map, int slot, uint8_t weapon, glm::vec3 eye,
                      glm::vec3 direction, WorldState &state, EventList &events) {
    const auto owner = static_cast<uint8_t>(slot);
    const glm::vec3 start = eye + (direction * kProjectileStartDistance);
    const ShotTrace shot = traceShot(map, state, slot, eye, start);
    if (isHit(shot)) {
        impact(map, owner, weapon, shot, direction, state, events);
        return;
    }
    for (Projectile &place : state.projectiles) {
        if (place.ticksLeft == 0) {
            place = {
                .origin = start,
                .velocity = direction * weaponTable()[weapon].projectileSpeed,
                .ticksLeft = kProjectileTicks,
                .owner = owner,
                .weapon = weapon,
            };
            return;
        }
    }
}

void advanceProjectiles(const MapData &map, WorldState &state, EventList &events) {
    for (Projectile &projectile : state.projectiles) {
        if (projectile.ticksLeft == 0) {
            continue;
        }
        // The gravity formula of PLAN 6: the move uses the mean of the old and the new speed.
        glm::vec3 mean = projectile.velocity;
        if (weaponTable()[projectile.weapon].gravity) {
            projectile.velocity.z -= kProjectileGravity * kTickSeconds;
            mean.z = (mean.z + projectile.velocity.z) * kHalf;
        }
        const ShotTrace shot = traceShot(map, state, projectile.owner, projectile.origin,
                                         projectile.origin + (mean * kTickSeconds));
        projectile.origin = shot.trace.end;
        --projectile.ticksLeft;
        if (isHit(shot) || projectile.ticksLeft == 0) {
            const Projectile ended = projectile;
            projectile = {};
            impact(map, ended.owner, ended.weapon, shot, unitOr(mean, glm::vec3(0.0f)), state,
                   events);
        }
    }
}

} // namespace p341
