#pragma once

#include "core/pcg32.h"
#include "map/map.h"
#include "sim/game_event.h"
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
};

inline constexpr uint8_t kBaseWeapon = 0;    // the ID of row 0
inline constexpr float kShotRange = 8192.0f; // of every trace
inline constexpr int32_t kInfiniteReserve = -1;
inline constexpr float kSpreadSpeedMin = 80.0f;    // no penalty for movement up to this speed
inline constexpr float kSpreadSpeedMax = 320.0f;   // the full penalty from this speed on
inline constexpr float kCrouchSpreadFactor = 0.8f; // [tune], crouched and on the ground

// The weapons. The ID of a weapon is its index here.
std::span<const WeaponRow> weaponTable();

// Damage step 1 of PLAN 8 for a trace: the damage of a hit in `zone` at `distance` from the eye,
// with falloff and the zone multiplier, rounded down.
int32_t traceDamage(const WeaponRow &row, float distance, HitZone zone);

// The spread of the next shot of the player of `slot` (PLAN 8), for its horizontal speed and its
// stance. Times the distance, it is the radius of the disc that the shot can hit.
float currentSpread(const WorldState &state, int slot);

// A random point of a disc of `radius` around (0, 0), uniform over the area. Draws two numbers.
glm::vec2 spreadOffset(Pcg32 &rng, float radius);

// The four functions below are internal to `sim`: tests and other modules go through World. The
// caller makes sure that the player is active and alive.

// The round start: a full magazine and the reserve of the row.
void refillWeapons(PlayerState &player);

// Counts the refire timer and the reload timer down by one tick. A reload whose timer gets to 0
// ends here, so the player can shoot on the same tick.
void advanceWeaponTimers(PlayerState &player);

// The weapon step of the player of `slot` (PLAN 8), after its move, because a shot starts at the
// eye. It starts a reload when the command holds the key, or fire with an empty magazine. If no
// reload runs, it fires when the command holds fire, the refire timer is 0 and the magazine has a
// shot. It fires, and starts a reload by itself, in `Playing` only. Returns true when it fired.
bool updateWeapon(const MapData &map, const UserCmd &cmd, int slot, WorldState &state,
                  EventList &events);

// Moves the recoil toward 0 by one tick. For a tick on which the player fires no shot.
void recoverRecoil(PlayerState &player);

} // namespace p341
