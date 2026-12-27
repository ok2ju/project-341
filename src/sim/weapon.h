#pragma once

#include "map/map.h"
#include "sim/game_event.h"
#include "sim/user_cmd.h"
#include "sim/world_state.h"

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
};

inline constexpr uint8_t kBaseWeapon = 0;    // the ID of row 0
inline constexpr float kShotRange = 8192.0f; // of every trace

// The weapons. The ID of a weapon is its index here.
std::span<const WeaponRow> weaponTable();

// Damage step 1 of PLAN 8 for a trace: the damage of a hit in `zone` at `distance` from the eye,
// with falloff and the zone multiplier, rounded down.
int32_t traceDamage(const WeaponRow &row, float distance, HitZone zone);

// Fires the base weapon of the player of `slot` when the command holds fire and the refire timer is
// 0, deals the damage of the hit and adds the events of the shot. The caller makes sure that the
// player is alive and the phase is `Playing`, and calls it after the move of the player, because
// the shot starts at the eye. Internal to `sim`: tests and other modules go through World.
void fireWeapon(const MapData &map, const UserCmd &cmd, int slot, WorldState &state,
                EventList &events);

} // namespace p341
