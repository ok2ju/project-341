#pragma once

#include "map/map.h"
#include "sim/game_event.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/world_state.h"

namespace p341 {

// The movement of one player (PLAN 6). Internal to `sim`: tests and other modules go through World.

// The top corner of the player box, relative to the origin.
constexpr glm::vec3 playerMaxs(bool crouched) {
    return {kPlayerMaxs.x, kPlayerMaxs.y, crouched ? kPlayerCrouchMaxZ : kPlayerMaxs.z};
}

// The ground check for a player that was just placed. Sets `grounded`. On the ground it also moves
// the player down to the floor and clips a velocity that points into it.
void updateGrounded(const MapData &map, const MoveTuning &tuning, PlayerState &player);

// Moves the player of `slot` by one tick and adds its events. Reads the buttons of the tick before
// from `lastButtons` and does not store the new ones.
void movePlayer(const MapData &map, const MoveTuning &tuning, const UserCmd &cmd, int slot,
                PlayerState &player, EventList &events);

} // namespace p341
