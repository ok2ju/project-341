#include "sim/weapon.h"

#include "sim/limits.h"
#include "sim/trace.h"
#include "sim/view.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace p341 {

namespace {

constexpr float kMaxPitch = 89.0f; // degrees, PLAN 5

// The index of the base weapon in `magazine` and `reserve`: weapon slot 1 of PLAN 8.
constexpr std::size_t kBaseSlot = 0;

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
        .magazine = 30,
        .reloadTicks = 250,
        .reserve = kInfiniteReserve,
        .spreadStill = 0.003f,
        .spreadMove = 0.045f,
        .spreadAir = 0.06f,
        .recoilPitch = 0.9f,
        .recoilYaw = 0.3f,
        .recoilMax = 5.0f,
        .recoilRecover = 5.0f,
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

// The end of a reload: the shots left in the magazine return to the reserve, and the magazine fills
// from the reserve as far as it can.
void finishReload(PlayerState &player) {
    int32_t &magazine = player.magazine[kBaseSlot];
    int32_t &reserve = player.reserve[kBaseSlot];
    const int32_t full = kWeapons[kBaseWeapon].magazine;
    if (reserve == kInfiniteReserve) {
        magazine = full;
        return;
    }
    const int32_t pool = reserve + magazine;
    magazine = std::min(full, pool);
    reserve = pool - magazine;
}

// The recoil of one shot. Draws one number.
void addRecoil(const WeaponRow &row, Pcg32 &rng, RecoilOffset &recoil) {
    recoil.pitch = std::min(recoil.pitch + row.recoilPitch, row.recoilMax);
    const float side = (2.0f * pcg32Unit(rng)) - 1.0f; // -1 to 1
    recoil.yaw = std::clamp(recoil.yaw + (row.recoilYaw * side), -row.recoilMax, row.recoilMax);
}

float towardZero(float value, float step) {
    return value > 0.0f ? std::max(value - step, 0.0f) : std::min(value + step, 0.0f);
}

// One shot of the kind `Hitscan`, the only kind in the table: one trace that hits the first enemy
// or the map. Draws three numbers: two for the spread, then one for the recoil.
void fireShot(const MapData &map, const UserCmd &cmd, int slot, WorldState &state,
              EventList &events) {
    PlayerState &shooter = state.players[static_cast<std::size_t>(slot)];
    const WeaponRow &row = kWeapons[kBaseWeapon];
    --shooter.magazine[kBaseSlot];
    shooter.refireTimer = row.fireInterval;

    const auto player = static_cast<uint8_t>(slot);
    const glm::vec3 eye = shooter.origin + glm::vec3(0.0f, 0.0f, eyeHeight(shooter.crouched));
    const float yaw = cmd.yaw + shooter.recoilOffset.yaw;
    const float pitch = std::clamp(cmd.pitch + shooter.recoilOffset.pitch, -kMaxPitch, kMaxPitch);
    const glm::vec3 forward = viewForward(yaw, pitch);
    const glm::vec3 right = viewRight(yaw);
    const glm::vec3 up = glm::cross(right, forward);
    const glm::vec2 offset = spreadOffset(state.rng, currentSpread(state, slot) * kShotRange);
    const glm::vec3 end = eye + (forward * kShotRange) + (right * offset.x) + (up * offset.y);
    addRecoil(row, state.rng, shooter.recoilOffset);

    const ShotTrace shot = traceShot(map, state, slot, eye, end);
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

} // namespace

std::span<const WeaponRow> weaponTable() { return kWeapons; }

int32_t traceDamage(const WeaponRow &row, float distance, HitZone zone) {
    return static_cast<int32_t>(std::floor(
        static_cast<float>(row.damage) * falloffFactor(row, distance) * zoneMultiplier(row, zone)));
}

float currentSpread(const WorldState &state, int slot) {
    const PlayerState &player = state.players[static_cast<std::size_t>(slot)];
    const WeaponRow &row = kWeapons[kBaseWeapon];
    const float speed = glm::length(glm::vec2(player.velocity));
    const float penalty =
        std::clamp((speed - kSpreadSpeedMin) / (kSpreadSpeedMax - kSpreadSpeedMin), 0.0f, 1.0f);
    const float spread = row.spreadStill + (row.spreadMove * penalty);
    if (!player.grounded) {
        return spread + row.spreadAir;
    }
    return player.crouched ? spread * kCrouchSpreadFactor : spread;
}

glm::vec2 spreadOffset(Pcg32 &rng, float radius) {
    // The square root makes the points uniform over the area. Without it they crowd at the centre.
    const float distance = radius * std::sqrt(pcg32Unit(rng));
    const float angle = 2.0f * std::numbers::pi_v<float> * pcg32Unit(rng);
    return {distance * std::cos(angle), distance * std::sin(angle)};
}

void refillWeapons(PlayerState &player) {
    player.magazine[kBaseSlot] = kWeapons[kBaseWeapon].magazine;
    player.reserve[kBaseSlot] = kWeapons[kBaseWeapon].reserve;
}

void advanceWeaponTimers(PlayerState &player) {
    player.refireTimer = std::max(player.refireTimer - 1, 0);
    if (player.reloadTimer == 0) {
        return;
    }
    --player.reloadTimer;
    if (player.reloadTimer == 0) {
        finishReload(player);
    }
}

bool updateWeapon(const MapData &map, const UserCmd &cmd, int slot, WorldState &state,
                  EventList &events) {
    PlayerState &player = state.players[static_cast<std::size_t>(slot)];
    const bool isFiring = state.phase == MatchPhase::Playing && (cmd.buttons & kButtonFire) != 0;
    const int32_t shots = player.magazine[kBaseSlot];
    const bool wantsReload = (cmd.buttons & kButtonReload) != 0 || (isFiring && shots == 0);
    if (wantsReload && player.reloadTimer == 0 && shots < kWeapons[kBaseWeapon].magazine &&
        player.reserve[kBaseSlot] != 0) {
        player.reloadTimer = kWeapons[kBaseWeapon].reloadTicks;
    }
    if (!isFiring || player.reloadTimer > 0 || player.refireTimer > 0 || shots == 0) {
        return false;
    }
    fireShot(map, cmd, slot, state, events);
    return true;
}

void recoverRecoil(PlayerState &player) {
    const float step = kWeapons[kBaseWeapon].recoilRecover * kTickSeconds;
    player.recoilOffset.pitch = towardZero(player.recoilOffset.pitch, step);
    player.recoilOffset.yaw = towardZero(player.recoilOffset.yaw, step);
}

} // namespace p341
