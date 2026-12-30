#pragma once

#include "map/map.h"
#include "sim/game_event.h"
#include "sim/world_state.h"

#include <glm/glm.hpp>

#include <cstdint>

namespace p341 {

// The projectiles of the weapon kind `Projectile` (PLAN 8). Internal to `sim`: tests and other
// modules go through World.

// True when `WorldState::projectiles` has a place for one more.
bool hasFreeProjectile(const WorldState &state);

// Starts a projectile of `weapon` `kProjectileStartDistance` from `eye` along the unit vector
// `direction`. It moves for the first time in `advanceProjectiles` of the same tick. When something
// is on the way to that start, the impact is there and at once, and no projectile starts. The
// caller makes sure that a place is free.
void launchProjectile(const MapData &map, int slot, uint8_t weapon, glm::vec3 eye,
                      glm::vec3 direction, WorldState &state, EventList &events);

// Step 4 of the tick (ADR 8): moves each projectile by one tick, in the order of the array. It ends
// with an impact where it hits an enemy or the map, or after `kProjectileTicks` moves.
void advanceProjectiles(const MapData &map, WorldState &state, EventList &events);

} // namespace p341
