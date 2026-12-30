#pragma once

#include "core/pcg32.h"
#include "map/map.h"
#include "sim/game_event.h"
#include "sim/model_box.h"
#include "sim/user_cmd.h"
#include "sim/world_state.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <span>

namespace p341 {

// The weapon table and the damage of a trace (PLAN 8, ADR 6.9).

enum class WeaponKind : uint8_t { Hitscan, Penetrating, Projectile, Beam, Charge };

// One weapon. A ticket adds the columns of PLAN 8 that it reads.
struct WeaponRow {
    WeaponKind kind;
    int32_t damage;       // of one hit, before falloff and the zone multiplier
    int32_t fireInterval; // ticks between two shots
    float falloffStart, falloffEnd, falloffMin; // two distances, and the factor from the second on
    float headMultiplier, legMultiplier;
    int32_t magazine;                         // shots in a full magazine
    int32_t reloadTicks;                      // ticks for one reload
    int32_t reserve;                          // at round start, kInfiniteReserve = infinite
    float spreadStill, spreadMove, spreadAir; // see `currentSpread`
    float recoilPitch, recoilYaw;             // degrees per shot
    float recoilMax;                          // degrees
    float recoilRecover;                      // degrees per second
    int32_t pelletCount;                      // Hitscan: traces per shot, 1 or more
    float zoomFov;                            // horizontal degrees while zoomed, 0 = no zoom
    float spreadZoomed;    // replaces `spreadStill` while zoomed. 0 in a row with no zoom
    float projectileSpeed; // units per second, Projectile only
    bool gravity;          // the projectile falls, Projectile only
    float splashRadius;    // units, 0: no splash
    float knockback;       // speed that a hit adds for each point of damage
    float beamRange;       // units of the trace, Beam only
    int32_t chargeTicks;   // ticks of held fire for a full charge, Charge only
    // A bot uses a signature weapon for a target from the first to the second distance, in units
    // (PLAN 9). 0 and 0 in the base weapon.
    float botRangeMin, botRangeMax;
    // The boxes of the weapon view (PLAN 10), in camera space: +X right, +Y up, -Z forward. Every
    // view ends at the same Z in front, because a tracer starts there (render/effects.cpp).
    std::span<const ModelBox> viewBoxes;
};

inline constexpr uint8_t kBaseWeapon = 0;    // the ID of row 0
inline constexpr float kShotRange = 8192.0f; // of every trace
inline constexpr int32_t kInfiniteReserve = -1;
inline constexpr int32_t kSwitchTicks = 50;              // [tune], for every weapon
inline constexpr int32_t kZoomInTicks = 25;              // [tune], from the button to the zoom
inline constexpr float kSpreadSpeedMin = 80.0f;          // no penalty for movement up to this speed
inline constexpr float kSpreadSpeedMax = 320.0f;         // the full penalty from this speed on
inline constexpr float kCrouchSpreadFactor = 0.8f;       // [tune], crouched and on the ground
inline constexpr float kProjectileStartDistance = 14.0f; // PLAN 8, from the eye along the shot
inline constexpr float kProjectileGravity = 800.0f;      // PLAN 8, units per second squared
inline constexpr int32_t kProjectileTicks = 15 * kTickRate; // PLAN 8, the most moves of one
inline constexpr int32_t kBeamEventTicks = 12; // [tune], between two WeaponFire of one beam

// The weapons. The ID of a weapon is its index here.
std::span<const WeaponRow> weaponTable();

// The ID of the weapon that `player` carries in `weaponSlot` (1 or 2). kNone: it carries none
// there.
uint8_t weaponInSlot(const PlayerState &player, int weaponSlot);

// Damage step 1 of PLAN 8 for a trace: the damage of a hit in `zone` at `distance` from the eye,
// with falloff and the zone multiplier, rounded down.
int32_t traceDamage(const WeaponRow &row, float distance, HitZone zone);

// Damage step 1 of PLAN 8 for splash. `distance` runs from the impact to the nearest point of the
// player box.
int32_t splashDamage(const WeaponRow &row, float distance);

// The spread of the next shot of the player of `slot` (PLAN 8) with the weapon in hand, for its
// horizontal speed, its stance, its zoom and its charge: a full charge takes `spreadStill` away.
// Times the distance, it is the radius of the disc that each pellet of the shot can hit.
float currentSpread(const WorldState &state, int slot);

// A random point of a disc of `radius` around (0, 0), uniform over the area. Draws two numbers.
glm::vec2 spreadOffset(Pcg32 &rng, float radius);

// The functions below are internal to `sim`: tests and other modules go through World. The caller
// makes sure that the player is active and alive.

// One hit on a living player, after damage step 1 of PLAN 8.
struct WeaponHit {
    uint8_t attacker = kNone; // the victim itself for own splash
    uint8_t victim = kNone;
    uint8_t weapon = kNone;
    HitZone zone = HitZone::None; // None: splash
    int32_t damage = 0;
    glm::vec3 pos{0.0f};
    glm::vec3 direction{0.0f}; // of the knockback, length 1
};

// Damage steps 2 to 6 of PLAN 8, for every weapon kind: the knockback with the full damage, the
// half for own splash, the damage reduction, the shield and the health. When nothing is left after
// step 4, only the push stays. At health 0 the victim dies and its timed effects end. The death
// counts for the victim, and the kill for an attacker that is another player.
void damagePlayer(const WeaponHit &hit, WorldState &state, EventList &events);

// The round start: a full magazine and the reserve of the row for each weapon that the player
// carries.
void refillWeapons(PlayerState &player);

// Counts the refire, the switch, the reload and the zoom timer down by one tick. A switch or a
// reload whose timer gets to 0 ends here, so the player can shoot on the same tick. A zoom whose
// timer gets to 0 starts here, so a shot on the same tick is a zoomed one.
void advanceWeaponTimers(PlayerState &player);

// The weapon step of the player of `slot` (PLAN 8), after its move, because a shot starts at the
// eye. A request for the other weapon starts a switch, and nothing else happens until it ends. With
// no switch, a reload starts when the command holds the key, or fire with an empty magazine. Then
// the zoom starts, goes on or ends: it needs a weapon with a `zoomFov`, the zoom button, no reload
// and a refire timer of 0. If no reload runs, the player fires when the command holds fire, the
// refire timer is 0, the magazine has a shot and, for the kind `Projectile`, a projectile has a
// free place. The kind `Charge` counts `chargeTimer` up in place of the shot, and fires on the
// first tick without fire when the charge is full. A tick on which it could not fire, or a release
// before that, ends the charge. Shots, and reloads without the key, come in `Playing` only. Returns
// true when it fired.
bool updateWeapon(const MapData &map, const UserCmd &cmd, int slot, WorldState &state,
                  EventList &events);

// Moves the recoil toward 0 by one tick. For a tick on which the player fires no shot.
void recoverRecoil(PlayerState &player);

} // namespace p341
