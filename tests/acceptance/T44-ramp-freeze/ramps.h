#pragma once

// Helpers for the tests of T44: the place where a box touches a brush plane, and the two starts
// behind that plane. The map helpers are those of T06 and the player helpers those of T07
// (choice 2 of plan.md).

#include <doctest/doctest.h>

#include "map/map.h"
#include "sim/trace.h"

#include "acceptance/T07-player-collision/players.h"

#include <glm/glm.hpp>

#include <string>

namespace ramps {

// The fall that finds a plane starts below the ceiling of the room and ends inside its floor.
inline constexpr float kFallTop = 480.0f;
inline constexpr float kFallBottom = -8.0f;

// The starts of plan.md, as a part of kTraceTouchDepth behind the plane.
inline constexpr float kTouchStartDepth = 0.5f;
inline constexpr float kDeepStartDepth = 2.0f;

// The middle of the ramp of ramp.map, which spans X 0 to 256. The slope plane is the only plane
// near a player box that touches the ramp there.
inline constexpr float kRampMiddleX = 128.0f;

// A box that touches one plane of a brush.
struct Contact {
    glm::vec3 origin{0.0f}; // of the box
    glm::vec3 normal{0.0f}; // of the plane, out of the brush
    int brush = -1;
};

// Where the box touches the map when it falls straight down at (x, y).
inline Contact touchBelow(const p341::MapData &map, float x, float y, glm::vec3 mins,
                          glm::vec3 maxs) {
    const p341::Trace fall = p341::traceBox(map, {x, y, kFallTop}, {x, y, kFallBottom}, mins, maxs);
    REQUIRE(fall.fraction < 1.0f);
    REQUIRE_FALSE(fall.startSolid);
    // PLAN 7: a trace stops kTraceStopDistance before the surface.
    return {.origin = fall.end - (fall.normal * p341::kTraceStopDistance),
            .normal = fall.normal,
            .brush = fall.brush};
}

// `S` of plan.md: behind the plane by half of the touch depth. The box touches the brush.
inline glm::vec3 touchStart(const Contact &contact) {
    return contact.origin - (contact.normal * (kTouchStartDepth * p341::kTraceTouchDepth));
}

// `D` of plan.md: behind the plane by twice the touch depth. The box is inside the brush.
inline glm::vec3 deepStart(const Contact &contact) {
    return contact.origin - (contact.normal * (kDeepStartDepth * p341::kTraceTouchDepth));
}

inline std::string text(const p341::Trace &trace) {
    return "fraction " + movement::num(trace.fraction) + ", end " + movement::vec(trace.end) +
           ", normal " + movement::vec(trace.normal) + ", brush " + std::to_string(trace.brush) +
           (trace.startSolid ? ", startSolid" : "");
}

} // namespace ramps
