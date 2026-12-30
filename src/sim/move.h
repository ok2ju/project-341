#pragma once

#include "map/map.h"
#include "sim/game_event.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/world_state.h"

#include <glm/glm.hpp>

namespace p341 {

// The movement of one player (PLAN 6). Internal to `sim`: tests and other modules go through World.
// The one other caller is `bots/nav_graph.cpp`, which simulates the jump pads on a state of its
// own.

// The ground check for a player that was just placed, against the map only. Sets `grounded`. On the
// ground it also moves the player down to the floor and clips a velocity that points into it.
void updateGrounded(const MapData &map, const MoveTuning &tuning, PlayerState &player);

// The horizontal direction of the movement keys of `cmd` (PLAN 6), length 1. Zero with no key.
glm::vec3 wishDirection(const UserCmd &cmd);

// Moves the player of `slot` by one tick, against the map and the current positions of the other
// living players, and adds its events. The skills that act on the player change its gravity, its
// max speed, its air acceleration and its wish speed, on top of `base`, and a tether sets its
// velocity first (PLAN 14). Reads the buttons of the tick before from `lastButtons` and does not
// store the new ones.
void movePlayer(const MapData &map, const MoveTuning &base, const UserCmd &cmd, int slot,
                WorldState &state, EventList &events);

} // namespace p341
