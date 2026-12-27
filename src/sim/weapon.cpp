#include "sim/weapon.h"

#include "sim/trace.h"
#include "sim/view.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace p341 {

namespace {

constexpr float kMaxPitch = 89.0f; // degrees, PLAN 5

// NOLINTBEGIN(readability-magic-numbers): each value has a name, the column that it fills

// The weapon table of PLAN 8. Every value is [tune].
constexpr std::array kWeapons{
    WeaponRow{
        .kind = WeaponKind::Hitscan,
        .damage = 20,
        .fireInterval = 12,
        .falloffStart = 1024.0f,
        .falloffEnd = 2048.0f,
        .falloffMin = 0.6f,
        .headMultiplier = 2.0f,
        .legMultiplier = 0.85f,
    },
};

// NOLINTEND(readability-magic-numbers): the end of the table

// 1 up to `falloffStart`, then a straight line down to `falloffMin` at `falloffEnd`. A row whose
// end is not greater than its start has no falloff.
float falloffFactor(const WeaponRow &row, float distance) {
    if (distance <= row.falloffStart || row.falloffEnd <= row.falloffStart) {
        return 1.0f;
    }
    if (distance >= row.falloffEnd) {
        return row.falloffMin;
    }
    return 1.0f + ((row.falloffMin - 1.0f) * (distance - row.falloffStart) /
                   (row.falloffEnd - row.falloffStart));
}

float zoneMultiplier(const WeaponRow &row, HitZone zone) {
    switch (zone) {
    case HitZone::Head:
        return row.headMultiplier;
    case HitZone::Legs:
        return row.legMultiplier;
    case HitZone::Body:
    case HitZone::None:
        break;
    }
    return 1.0f;
}

// Damage steps 5 and 6 of PLAN 8: the shield absorbs first and health takes the rest. At health 0
// the victim dies and both counts gain 1. Damage steps 2 to 4 come with the first weapon or effect
// that uses them.
void damagePlayer(int attacker, const ShotTrace &shot, int32_t damage, WorldState &state,
                  EventList &events) {
    PlayerState &victim = state.players[shot.player];
    const int32_t absorbed = std::min(victim.shield, damage);
    victim.shield -= absorbed;
    victim.health = std::max(victim.health - (damage - absorbed), 0);
    const auto other = static_cast<uint8_t>(attacker);
    events.push({
        .type = EventType::Damage,
        .player = shot.player,
        .other = other,
        .zone = shot.zone,
        .amount = static_cast<float>(damage),
        .pos = shot.trace.end,
    });
    if (victim.health > 0) {
        return;
    }
    victim.alive = false;
    ++victim.deaths;
    ++state.players[other].kills;
    events.push({
        .type = EventType::Death,
        .player = shot.player,
        .other = other,
        .param = kBaseWeapon,
        .zone = shot.zone,
    });
}

} // namespace

std::span<const WeaponRow> weaponTable() { return kWeapons; }

int32_t traceDamage(const WeaponRow &row, float distance, HitZone zone) {
    return static_cast<int32_t>(std::floor(
        static_cast<float>(row.damage) * falloffFactor(row, distance) * zoneMultiplier(row, zone)));
}

// The kind `Hitscan`, the only kind in the table: one trace that hits the first enemy or the map.
void fireWeapon(const MapData &map, const UserCmd &cmd, int slot, WorldState &state,
                EventList &events) {
    PlayerState &shooter = state.players[static_cast<std::size_t>(slot)];
    if ((cmd.buttons & kButtonFire) == 0 || shooter.refireTimer > 0) {
        return;
    }
    const WeaponRow &row = kWeapons[kBaseWeapon];
    shooter.refireTimer = row.fireInterval;

    const auto player = static_cast<uint8_t>(slot);
    const glm::vec3 eye = shooter.origin + glm::vec3(0.0f, 0.0f, eyeHeight(shooter.crouched));
    const glm::vec3 direction = viewForward(cmd.yaw, std::clamp(cmd.pitch, -kMaxPitch, kMaxPitch));
    const ShotTrace shot = traceShot(map, state, slot, eye, eye + direction * kShotRange);
    events.push(
        {.type = EventType::WeaponFire, .player = player, .param = kBaseWeapon, .pos = eye});
    events.push({
        .type = EventType::Impact,
        .player = player,
        .other = shot.player,
        .param = kBaseWeapon,
        .pos = eye,
        .pos2 = shot.trace.end,
    });
    if (shot.player != kNone) {
        const float distance = glm::distance(eye, shot.trace.end);
        damagePlayer(slot, shot, traceDamage(row, distance, shot.zone), state, events);
    }
}

} // namespace p341
