#pragma once

#include "map/map.h"
#include "sim/limits.h"

#include <glm/glm.hpp>

#include <cstdint>

namespace p341 {

struct WorldState;

// The collision queries against the solid brushes of the map and the player boxes (PLAN 7,
// ADR 6.5).

inline constexpr float kTraceStopDistance = 0.03125f; // from the surface, along its normal

// A box that is behind a plane of a brush by at most this depth touches the brush there and is not
// inside it. Rounding can put a box that far behind a plane. Player boxes have no such depth.
inline constexpr float kTraceTouchDepth = 0.01f;

struct Trace {
    float fraction = 1.0f; // of the move, 0 to 1
    glm::vec3 end{0.0f};
    glm::vec3 normal{0.0f}; // of the face plane or bevel plane that stopped the box
    int brush = -1;         // index in MapData::brushes
    // The box starts inside `brush`: more than `kTraceTouchDepth` behind every plane of it.
    bool startSolid = false;
};

// Moves the box `mins` to `maxs`, relative to its origin, from `from` to `to`. A box of size zero
// is a ray. When several brushes stop the move at one fraction, or hold the start, `brush` is the
// lowest index. Allocates no memory.
Trace traceBox(const MapData &map, glm::vec3 from, glm::vec3 to, glm::vec3 mins, glm::vec3 maxs);

// The same result from a test of every brush, with no grid. For the grid test only.
Trace traceBoxBruteForce(const MapData &map, glm::vec3 from, glm::vec3 to, glm::vec3 mins,
                         glm::vec3 maxs);

struct MoveTrace {
    Trace trace;
    uint8_t player = kNone; // the slot whose box stopped the move
};

// `traceBox` plus the boxes of the players that block the player of `slot`: every other living
// player whose box does not overlap the moving box at `from`. A player stops the box like a brush
// of the same size, but `brush` stays -1. At one fraction the map comes before a player, and a
// lower slot before a higher one. Allocates no memory.
MoveTrace traceMove(const MapData &map, const WorldState &state, int slot, glm::vec3 from,
                    glm::vec3 to, glm::vec3 mins, glm::vec3 maxs);

// True when the box `mins` to `maxs` at `origin` is partly inside the brush, solid or not. A box
// that only touches the brush is not. This test is exact: it does not use `kTraceTouchDepth`.
bool boxOverlapsBrush(const Brush &brush, glm::vec3 origin, glm::vec3 mins, glm::vec3 maxs);

} // namespace p341
