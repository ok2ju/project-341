#pragma once

// Helpers for the tests of T05: the player box, small inline maps and text for a failed check.

#include <doctest/doctest.h>

#include "map/map.h"
#include "sim/trace.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace collision {

// The standing player box (PLAN 5).
inline constexpr glm::vec3 kPlayerMins(-15.0f, -15.0f, -24.0f);
inline constexpr glm::vec3 kPlayerMaxs(15.0f, 15.0f, 32.0f);
inline constexpr glm::vec3 kRay(0.0f); // mins and maxs of a ray

// The brushes of the shared fixture maps flat.map and ramp.map, in file order.
inline constexpr int kFloor = 0;
inline constexpr int kWestWall = 2;
inline constexpr int kEastWall = 3;
inline constexpr int kRamp = 6; // ramp.map only

inline std::string num(float value) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.9g", static_cast<double>(value));
    return buffer;
}

inline std::string vec(glm::vec3 v) { return num(v.x) + " " + num(v.y) + " " + num(v.z); }

inline std::string text(const p341::Trace &trace) {
    return "fraction " + num(trace.fraction) + ", end " + vec(trace.end) + ", normal " +
           vec(trace.normal) + ", brush " + std::to_string(trace.brush) + ", startSolid " +
           (trace.startSolid ? "true" : "false");
}

// Every field is equal, with no tolerance.
inline bool isSame(const p341::Trace &a, const p341::Trace &b) {
    return a.fraction == b.fraction && a.end == b.end && a.normal == b.normal &&
           a.brush == b.brush && a.startSolid == b.startSolid;
}

// --- Map text (Valve 220) ------------------------------------------------------------------------

using FacePoints = std::array<glm::vec3, 3>;

// One convex brush. The three points of a face may stand in any order: `inside` is a point inside
// the brush, and it decides which way the normal points.
inline std::string brush(const std::vector<FacePoints> &faces, glm::vec3 inside,
                         std::string_view material = "wall") {
    std::string result = "{\n";
    for (const FacePoints &face : faces) {
        glm::vec3 second = face[1];
        glm::vec3 third = face[2];
        // PLAN 7: the outward normal is normalize(cross(p3 - p1, p2 - p1)).
        if (glm::dot(glm::cross(third - face[0], second - face[0]), inside - face[0]) > 0.0f) {
            std::swap(second, third);
        }
        const glm::vec3 n = glm::abs(glm::cross(third - face[0], second - face[0]));
        const char *axes = "[ 1 0 0 0 ] [ 0 -1 0 0 ]";
        if (n.x >= n.y && n.x >= n.z) {
            axes = "[ 0 1 0 0 ] [ 0 0 -1 0 ]";
        } else if (n.y >= n.z) {
            axes = "[ 1 0 0 0 ] [ 0 0 -1 0 ]";
        }
        result += "( " + vec(face[0]) + " ) ( " + vec(second) + " ) ( " + vec(third) + " ) " +
                  std::string(material) + " " + axes + " 0 1 1\n";
    }
    return result + "}\n";
}

inline std::string box(glm::vec3 mins, glm::vec3 maxs, std::string_view material = "wall") {
    const glm::vec3 x(maxs.x - mins.x, 0.0f, 0.0f);
    const glm::vec3 y(0.0f, maxs.y - mins.y, 0.0f);
    const glm::vec3 z(0.0f, 0.0f, maxs.z - mins.z);
    return brush({{mins, mins + y, mins + z},
                  {mins, mins + x, mins + z},
                  {mins, mins + x, mins + y},
                  {maxs, maxs - y, maxs - z},
                  {maxs, maxs - x, maxs - z},
                  {maxs, maxs - x, maxs - y}},
                 (mins + maxs) * 0.5f, material);
}

// One entity. `keys` holds whole lines, each with its line end.
inline std::string entity(std::string_view classname, std::string_view keys,
                          std::string_view brushes) {
    return "{\n\"classname\" \"" + std::string(classname) + "\"\n" + std::string(keys) +
           std::string(brushes) + "}\n";
}

inline std::string world(std::string_view brushes) { return entity("worldspawn", "", brushes); }

inline p341::MapData parsed(const std::string &mapText) {
    p341::MapResult result = p341::parseMap(mapText);
    INFO(result.message);
    REQUIRE(result.ok);
    return std::move(result.map);
}

inline p341::MapData loaded(std::string_view path) {
    p341::MapResult result = p341::loadMap(path);
    INFO(result.message);
    REQUIRE(result.ok);
    REQUIRE_FALSE(result.map.brushes.empty());
    return std::move(result.map);
}

inline p341::MapData flatMap() { return loaded(P341_SUPPORT_MAP_DIR "/flat.map"); }
inline p341::MapData rampMap() { return loaded(P341_SUPPORT_MAP_DIR "/ramp.map"); }
inline p341::MapData arenaMap() { return loaded(P341_ASSET_DIR "/maps/arena01.map"); }

// One pillar from Z 0 to Z 128. Seen from above it is a square that stands on a corner: its
// corners are (64, 0), (0, 64), (-64, 0) and (0, -64).
inline p341::MapData pillarMap() {
    const glm::vec3 east(64.0f, 0.0f, 0.0f);
    const glm::vec3 north(0.0f, 64.0f, 0.0f);
    const glm::vec3 up(0.0f, 0.0f, 128.0f);
    return parsed(world(brush({{east, north, east + up},
                               {north, -east, north + up},
                               {-east, -north, -east + up},
                               {-north, east, -north + up},
                               {east, north, -east},
                               {east + up, north + up, up - east}},
                              up * 0.5f)));
}

// One tetrahedron with a corner at the origin and three edges of 128 units along +X, +Y and +Z.
inline p341::MapData tetrahedronMap() {
    const glm::vec3 o(0.0f);
    const glm::vec3 x(128.0f, 0.0f, 0.0f);
    const glm::vec3 y(0.0f, 128.0f, 0.0f);
    const glm::vec3 z(0.0f, 0.0f, 128.0f);
    return parsed(world(brush({{o, x, y}, {o, x, z}, {o, y, z}, {x, y, z}}, glm::vec3(16.0f))));
}

} // namespace collision
