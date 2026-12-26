#pragma once

// Maps for the tests of T06: the shared fixture maps, arena01 and small inline maps. Every inline
// map is the room of flat.map with a few more brushes or entities.

#include <doctest/doctest.h>

#include "map/map.h"

#include <glm/glm.hpp>

#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace movement {

inline std::string num(float value) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.9g", static_cast<double>(value));
    return buffer;
}

inline std::string vec(glm::vec3 v) { return num(v.x) + " " + num(v.y) + " " + num(v.z); }

// --- Map text (Valve 220) ------------------------------------------------------------------------

using FacePoints = std::array<glm::vec3, 3>;

// One convex brush. The three points of a face may stand in any order: `inside` is a point inside
// the brush, and it decides which way the normal points.
inline std::string brush(const std::vector<FacePoints> &faces, glm::vec3 inside,
                         std::string_view material = "trim") {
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

inline std::string box(glm::vec3 mins, glm::vec3 maxs, std::string_view material = "trim") {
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

// A wedge on the floor. It is `length` long in X from `minX`, spans Y -128 to 128 and rises from
// 0 to `height` toward +X. Its high end is a wall.
inline std::string wedge(float minX, float length, float height) {
    const glm::vec3 lowSouth(minX, -128.0f, 0.0f);
    const glm::vec3 lowNorth(minX, 128.0f, 0.0f);
    const glm::vec3 highSouth(minX + length, -128.0f, 0.0f);
    const glm::vec3 highNorth(minX + length, 128.0f, 0.0f);
    const glm::vec3 up(0.0f, 0.0f, height);
    return brush({{lowSouth, highSouth, lowNorth},
                  {highSouth, highSouth + up, highNorth},
                  {lowSouth, highSouth + up, highSouth},
                  {lowNorth, highNorth, highNorth + up},
                  {lowSouth, lowNorth, highSouth + up}},
                 glm::vec3(minX + length * 0.75f, 0.0f, height * 0.25f));
}

// One entity. `keys` holds whole lines, each with its line end.
inline std::string entity(std::string_view classname, std::string_view keys,
                          std::string_view brushes = "") {
    return "{\n\"classname\" \"" + std::string(classname) + "\"\n" + std::string(keys) +
           std::string(brushes) + "}\n";
}

inline std::string spawn(glm::vec3 origin, float angle, int side) {
    return entity("spawn", "\"origin\" \"" + vec(origin) + "\"\n\"angle\" \"" + num(angle) +
                               "\"\n\"side\" \"" + std::to_string(side) + "\"\n");
}

// A jump pad: the volume and the target that it names.
inline std::string jumpPad(glm::vec3 mins, glm::vec3 maxs, glm::vec3 target) {
    return entity("trigger_push", "\"target\" \"pad\"\n", box(mins, maxs, "pad")) +
           entity("target_position",
                  "\"origin\" \"" + vec(target) + "\"\n\"targetname\" \"pad\"\n");
}

// The brushes of flat.map: the top of the floor is Z 0, the walls stand at X and Y -1024 and
// 1024, and the ceiling is at Z 512.
inline std::string roomBrushes() {
    return box({-1040.0f, -1040.0f, -16.0f}, {1040.0f, 1040.0f, 0.0f}, "floor") +
           box({-1040.0f, -1040.0f, 512.0f}, {1040.0f, 1040.0f, 528.0f}, "sky") +
           box({-1040.0f, -1040.0f, 0.0f}, {-1024.0f, 1040.0f, 512.0f}, "wall") +
           box({1024.0f, -1040.0f, 0.0f}, {1040.0f, 1040.0f, 512.0f}, "wall") +
           box({-1024.0f, -1040.0f, 0.0f}, {1024.0f, -1024.0f, 512.0f}, "wall") +
           box({-1024.0f, 1024.0f, 0.0f}, {1024.0f, 1040.0f, 512.0f}, "wall");
}

// --- Maps ----------------------------------------------------------------------------------------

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

// Room 2048 x 2048 x 512, spawn points at (-512, 0, 24) and (512, 0, 24).
inline p341::MapData flatMap() { return loaded(P341_SUPPORT_MAP_DIR "/flat.map"); }
// flat.map with one ramp: X 0 to 256, Y -128 to 128, height 0 at X 0 rising to 128 at X 256.
inline p341::MapData rampMap() { return loaded(P341_SUPPORT_MAP_DIR "/ramp.map"); }
inline p341::MapData arenaMap() { return loaded(P341_ASSET_DIR "/maps/arena01.map"); }

// The room with `brushes` added to it, the two spawn points of flat.map, and `entities`.
inline p341::MapData roomMap(std::string_view brushes, std::string_view entities = "") {
    return parsed(entity("worldspawn", "", roomBrushes() + std::string(brushes)) +
                  spawn({-512.0f, 0.0f, 24.0f}, 0.0f, 0) + spawn({512.0f, 0.0f, 24.0f}, 180.0f, 1) +
                  std::string(entities));
}

// The room with `side0` spawn points on side 0 and `side1` on side 1, 64 units apart.
inline p341::MapData spawnCountMap(int side0, int side1) {
    std::string spawns;
    for (int i = 0; i < side0; ++i) {
        spawns += spawn({-512.0f, 64.0f * static_cast<float>(i), 24.0f}, 0.0f, 0);
    }
    for (int i = 0; i < side1; ++i) {
        spawns += spawn({512.0f, 64.0f * static_cast<float>(i), 24.0f}, 180.0f, 1);
    }
    return parsed(entity("worldspawn", "", roomBrushes()) + spawns);
}

} // namespace movement
