#pragma once

#include "map/map.h"
#include "sim/game_event.h"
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

struct ShotTrace {
    Trace trace;
    uint8_t player = kNone; // the enemy that the shot hits
    HitZone zone = HitZone::None;
};

// What a shot can hit of a player, relative to its origin (PLAN 5). The legs are the part of the
// body box below `legSplitZ`.
struct HitVolumes {
    glm::vec3 bodyMins, bodyMaxs;
    glm::vec3 headMins, headMaxs;
    float legSplitZ;
};

// The one source of the hit volumes. Crouch lowers the head box and the leg split together with the
// top of the body box.
HitVolumes hitVolumes(bool crouched);

// A ray against the map and the hit volumes of the living enemies of `slot` (PLAN 8). For each
// enemy the head box comes before the body box, also when the ray enters the body box first. A body
// hit is a leg hit when the ray enters the box below the leg split. When a player is hit, `end` is
// the point where the ray enters the box of the zone, and `brush` is -1. When not, `trace` is the
// result of `traceBox`. At one fraction the map comes before a player, and a lower slot before a
// higher one. Allocates no memory.
ShotTrace traceShot(const MapData &map, const WorldState &state, int slot, glm::vec3 from,
                    glm::vec3 to);

// Internal to `sim`. The same ray against the hit volumes of the player of `other` alone, for a
// shot that passes through players: no map and no other player stops it. `player` stays kNone when
// the ray misses, or when that player is dead or no enemy of `slot`.
ShotTrace traceEnemy(const WorldState &state, int slot, int other, glm::vec3 from, glm::vec3 to);

// True when the box `mins` to `maxs` at `origin` is partly inside the brush, solid or not. A box
// that only touches the brush is not. This test is exact: it does not use `kTraceTouchDepth`.
bool boxOverlapsBrush(const Brush &brush, glm::vec3 origin, glm::vec3 mins, glm::vec3 maxs);

} // namespace p341
