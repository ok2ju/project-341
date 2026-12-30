#include "sim/weapon.h"

#include "sim/character.h"
#include "sim/limits.h"
#include "sim/skill.h"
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

// The weapon views [tune].

// The body, the barrel and the grip of the base weapon.
constexpr auto kBaseView = std::to_array<ModelBox>({
    {.mins = {3.0f, -4.6f, -12.0f}, .maxs = {4.6f, -2.6f, -5.0f}},
    {.mins = {3.4f, -3.6f, -20.0f}, .maxs = {4.2f, -2.8f, -12.0f}},
    {.mins = {3.3f, -5.8f, -10.0f}, .maxs = {4.3f, -4.6f, -8.0f}},
});

// The body, the wide muzzle, the thick barrel and the grip of the scatter gun.
constexpr auto kScatterGunView = std::to_array<ModelBox>({
    {.mins = {2.7f, -5.0f, -13.0f}, .maxs = {4.9f, -2.5f, -8.0f}},
    {.mins = {2.3f, -4.6f, -20.0f}, .maxs = {5.3f, -2.2f, -17.5f}},
    {.mins = {2.9f, -4.2f, -17.5f}, .maxs = {4.7f, -2.6f, -13.0f}},
    {.mins = {3.3f, -6.2f, -11.5f}, .maxs = {4.3f, -5.0f, -9.5f}},
});

// The body, the thin barrel, the scope and the grip of the long rifle.
constexpr auto kLongRifleView = std::to_array<ModelBox>({
    {.mins = {3.3f, -4.2f, -12.0f}, .maxs = {4.3f, -2.9f, -4.5f}},
    {.mins = {3.6f, -3.6f, -20.0f}, .maxs = {4.0f, -3.2f, -12.0f}},
    {.mins = {3.5f, -2.7f, -11.0f}, .maxs = {4.1f, -2.1f, -6.5f}},
    {.mins = {3.4f, -5.4f, -9.5f}, .maxs = {4.2f, -4.2f, -8.0f}},
});

// NOLINTBEGIN(readability-magic-numbers): each value has a name, the column that it fills

// The weapon table of PLAN 8 and PLAN 14. Every value is [tune].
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
        .pelletCount = 1,
        .zoomFov = 0.0f,
        .spreadZoomed = 0.0f,
        .botRangeMin = 0.0f,
        .botRangeMax = 0.0f,
        .viewBoxes = kBaseView,
    },
    WeaponRow{
        // The scatter gun of Bolt.
        .kind = WeaponKind::Hitscan,
        .damage = 13,
        .fireInterval = 100,
        .falloffStart = 256.0f,
        .falloffEnd = 768.0f,
        .falloffMin = 0.25f,
        .headMultiplier = 1.5f,
        .legMultiplier = 0.85f,
        .magazine = 5,
        .reloadTicks = 300,
        .reserve = 10,
        .spreadStill = 0.05f,
        .spreadMove = 0.01f,
        .spreadAir = 0.02f,
        .recoilPitch = 3.0f,
        .recoilYaw = 0.5f,
        .recoilMax = 6.0f,
        .recoilRecover = 8.0f,
        .pelletCount = 8,
        .zoomFov = 0.0f,
        .spreadZoomed = 0.0f,
        .botRangeMin = 0.0f,
        .botRangeMax = 400.0f,
        .viewBoxes = kScatterGunView,
    },
    WeaponRow{
        // The long rifle of Mast.
        .kind = WeaponKind::Hitscan,
        .damage = 80,
        .fireInterval = 150,
        .falloffStart = 8192.0f,
        .falloffEnd = 8192.0f,
        .falloffMin = 1.0f,
        .headMultiplier = 2.0f,
        .legMultiplier = 0.85f,
        .magazine = 5,
        .reloadTicks = 375,
        .reserve = 10,
        .spreadStill = 0.02f,
        .spreadMove = 0.08f,
        .spreadAir = 0.12f,
        .recoilPitch = 4.0f,
        .recoilYaw = 1.0f,
        .recoilMax = 8.0f,
        .recoilRecover = 10.0f,
        .pelletCount = 1,
        .zoomFov = 30.0f,
        .spreadZoomed = 0.0f,
        .botRangeMin = 900.0f,
        .botRangeMax = 8192.0f,
        .viewBoxes = kLongRifleView,
    },
};

// NOLINTEND(readability-magic-numbers): the end of the table

// The ID of the weapon in hand. Never kNone: only a switch changes `weaponSlot`, and it brings only
// a weapon that the player carries.
uint8_t weaponInHand(const PlayerState &player) { return weaponInSlot(player, player.weaponSlot); }

const WeaponRow &rowInHand(const PlayerState &player) { return kWeapons[weaponInHand(player)]; }

// The index of the weapon in hand in `magazine` and `reserve`.
std::size_t indexInHand(const PlayerState &player) {
    return static_cast<std::size_t>(player.weaponSlot - kBaseSlot);
}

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

// Ends the zoom, and a zoom-in loses its progress.
void stopZoom(PlayerState &player) {
    player.zoomTimer = 0;
    player.zoomed = false;
}

// Damage steps 5 and 6 of PLAN 8: the shield absorbs first and health takes the rest. At health 0
// the victim dies, its timed effects end and both counts gain 1. Damage steps 2 to 4 come with the
// first weapon or effect that uses them.
void damagePlayer(int attacker, uint8_t weapon, const ShotTrace &shot, int32_t damage,
                  WorldState &state, EventList &events) {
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
    stopZoom(victim); // the camera can stay on a dead player
    endEffects(victim);
    ++victim.deaths;
    ++state.players[other].kills;
    events.push({
        .type = EventType::Death,
        .player = shot.player,
        .other = other,
        .param = weapon,
        .zone = shot.zone,
    });
}

// The end of a reload: the shots left in the magazine return to the reserve, and the magazine fills
// from the reserve as far as it can.
void finishReload(PlayerState &player) {
    int32_t &magazine = player.magazine[indexInHand(player)];
    int32_t &reserve = player.reserve[indexInHand(player)];
    const int32_t full = rowInHand(player).magazine;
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

// A request for `wanted`, the slot of `UserCmd::weapon`. It starts a switch when the player carries
// a weapon there that is not in hand and not on its way. A request for the slot in hand during a
// switch is the way back, and it takes the full time too. A reload loses its progress.
void requestSwitch(int slot, uint8_t wanted, PlayerState &player, EventList &events) {
    const uint8_t current = player.switchTimer > 0 ? player.pendingSlot : player.weaponSlot;
    const uint8_t weapon = weaponInSlot(player, wanted);
    if (wanted == current || weapon == kNone) {
        return;
    }
    player.pendingSlot = wanted;
    player.switchTimer = kSwitchTicks;
    player.reloadTimer = 0;
    player.recoilOffset = {};
    events.push({
        .type = EventType::WeaponSwitch,
        .player = static_cast<uint8_t>(slot),
        .param = weapon,
        .pos = player.origin,
    });
}

// The zoom step of a player with no switch running. The zoom-in starts on the first tick on which
// every condition holds, and `advanceWeaponTimers` ends it.
void updateZoom(const UserCmd &cmd, PlayerState &player) {
    const bool canZoom = rowInHand(player).zoomFov > 0.0f && (cmd.buttons & kButtonZoom) != 0 &&
                         player.reloadTimer == 0 && player.refireTimer == 0;
    if (!canZoom) {
        stopZoom(player);
    } else if (!player.zoomed && player.zoomTimer == 0) {
        player.zoomTimer = kZoomInTicks;
    }
}

// One shot of the kind `Hitscan`, the only kind in the table: `pelletCount` traces, and each hits
// the first enemy or the map. The pellets apply in order, so one after a death passes through the
// dead player. Draws two numbers for the spread of each pellet, then one for the recoil. The shot
// uses the zoom and ends it.
void fireShot(const MapData &map, const UserCmd &cmd, int slot, WorldState &state,
              EventList &events) {
    PlayerState &shooter = state.players[static_cast<std::size_t>(slot)];
    const uint8_t weapon = weaponInHand(shooter);
    const WeaponRow &row = kWeapons[weapon];
    --shooter.magazine[indexInHand(shooter)];
    shooter.refireTimer = row.fireInterval;

    const auto player = static_cast<uint8_t>(slot);
    const glm::vec3 eye = shooter.origin + glm::vec3(0.0f, 0.0f, eyeHeight(shooter.crouched));
    const ViewAngles aim = recoiledView({.yaw = cmd.yaw, .pitch = cmd.pitch}, shooter.recoilOffset);
    const glm::vec3 forward = viewForward(aim.yaw, aim.pitch);
    const glm::vec3 right = viewRight(aim.yaw);
    const glm::vec3 up = glm::cross(right, forward);
    const float radius = currentSpread(state, slot) * kShotRange;
    events.push({.type = EventType::WeaponFire, .player = player, .param = weapon, .pos = eye});
    for (int32_t pellet = 0; pellet < row.pelletCount; ++pellet) {
        const glm::vec2 offset = spreadOffset(state.rng, radius);
        const glm::vec3 end = eye + (forward * kShotRange) + (right * offset.x) + (up * offset.y);
        const ShotTrace shot = traceShot(map, state, slot, eye, end);
        events.push({
            .type = EventType::Impact,
            .player = player,
            .other = shot.player,
            .param = weapon,
            .pos = eye,
            .pos2 = shot.trace.end,
        });
        if (shot.player != kNone) {
            const float distance = glm::distance(eye, shot.trace.end);
            damagePlayer(slot, weapon, shot, traceDamage(row, distance, shot.zone), state, events);
        }
    }
    addRecoil(row, state.rng, shooter.recoilOffset);
    stopZoom(shooter);
}

} // namespace

std::span<const WeaponRow> weaponTable() { return kWeapons; }

uint8_t weaponInSlot(const PlayerState &player, int weaponSlot) {
    const std::span<const CharacterRow> characters = characterTable();
    switch (weaponSlot) {
    case kBaseSlot:
        return kBaseWeapon;
    case kSignatureSlot:
        return player.character < characters.size() ? characters[player.character].signatureWeapon
                                                    : kNone;
    default:
        return kNone;
    }
}

int32_t traceDamage(const WeaponRow &row, float distance, HitZone zone) {
    return static_cast<int32_t>(std::floor(
        static_cast<float>(row.damage) * falloffFactor(row, distance) * zoneMultiplier(row, zone)));
}

float currentSpread(const WorldState &state, int slot) {
    const PlayerState &player = state.players[static_cast<std::size_t>(slot)];
    const WeaponRow &row = rowInHand(player);
    const float speed = glm::length(glm::vec2(player.velocity));
    const float penalty =
        std::clamp((speed - kSpreadSpeedMin) / (kSpreadSpeedMax - kSpreadSpeedMin), 0.0f, 1.0f);
    const float still = player.zoomed ? row.spreadZoomed : row.spreadStill;
    const float spread = still + (row.spreadMove * penalty);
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
    for (int weaponSlot = kBaseSlot; weaponSlot <= kWeaponSlots; ++weaponSlot) {
        const uint8_t weapon = weaponInSlot(player, weaponSlot);
        const bool hasWeapon = weapon != kNone;
        const auto index = static_cast<std::size_t>(weaponSlot - 1);
        player.magazine[index] = hasWeapon ? kWeapons[weapon].magazine : 0;
        player.reserve[index] = hasWeapon ? kWeapons[weapon].reserve : 0;
    }
}

void advanceWeaponTimers(PlayerState &player) {
    player.refireTimer = std::max(player.refireTimer - 1, 0);
    // A switch and a reload never run together.
    if (player.switchTimer > 0) {
        --player.switchTimer;
        if (player.switchTimer == 0) {
            player.weaponSlot = player.pendingSlot;
            player.pendingSlot = 0;
        }
    }
    if (player.reloadTimer > 0) {
        --player.reloadTimer;
        if (player.reloadTimer == 0) {
            finishReload(player);
        }
    }
    if (player.zoomTimer > 0) {
        --player.zoomTimer;
        player.zoomed = player.zoomTimer == 0;
    }
}

bool updateWeapon(const MapData &map, const UserCmd &cmd, int slot, WorldState &state,
                  EventList &events) {
    PlayerState &player = state.players[static_cast<std::size_t>(slot)];
    requestSwitch(slot, cmd.weapon, player, events);
    if (player.switchTimer > 0) {
        stopZoom(player);
        return false;
    }
    const WeaponRow &row = rowInHand(player);
    const bool isFiring = state.phase == MatchPhase::Playing && (cmd.buttons & kButtonFire) != 0;
    const int32_t shots = player.magazine[indexInHand(player)];
    const bool wantsReload = (cmd.buttons & kButtonReload) != 0 || (isFiring && shots == 0);
    if (wantsReload && player.reloadTimer == 0 && shots < row.magazine &&
        player.reserve[indexInHand(player)] != 0) {
        player.reloadTimer = row.reloadTicks;
    }
    updateZoom(cmd, player);
    if (!isFiring || player.reloadTimer > 0 || player.refireTimer > 0 || shots == 0) {
        return false;
    }
    fireShot(map, cmd, slot, state, events);
    return true;
}

void recoverRecoil(PlayerState &player) {
    const float step = rowInHand(player).recoilRecover * kTickSeconds;
    player.recoilOffset.pitch = towardZero(player.recoilOffset.pitch, step);
    player.recoilOffset.yaw = towardZero(player.recoilOffset.yaw, step);
}

} // namespace p341
