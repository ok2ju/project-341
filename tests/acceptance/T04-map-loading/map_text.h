#pragma once

// Helpers for the tests of T04: they build the text of small Valve 220 maps and compare results.

#include <doctest/doctest.h>

#include "map/map.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace map_text {

// A number as the map text holds it. %.9g gives every float back exactly.
inline std::string num(float value) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.9g", static_cast<double>(value));
    return buffer;
}

inline std::string vec(glm::vec3 v) { return num(v.x) + " " + num(v.y) + " " + num(v.z); }

inline bool near(glm::vec3 a, glm::vec3 b, float tolerance = 0.01f) {
    return glm::distance(a, b) <= tolerance;
}

// One face line, with no line end. The plane normal is normalize(cross(p3 - p1, p2 - p1)) and
// points out of the brush (PLAN 7). The texture axes are two world axes across the normal.
inline std::string faceLine(glm::vec3 p1, glm::vec3 p2, glm::vec3 p3, std::string_view material) {
    const glm::vec3 n = glm::abs(glm::cross(p3 - p1, p2 - p1));
    const char *axes = "[ 1 0 0 0 ] [ 0 -1 0 0 ]";
    if (n.x >= n.y && n.x >= n.z) {
        axes = "[ 0 1 0 0 ] [ 0 0 -1 0 ]";
    } else if (n.y >= n.z) {
        axes = "[ 1 0 0 0 ] [ 0 0 -1 0 ]";
    }
    return "( " + vec(p1) + " ) ( " + vec(p2) + " ) ( " + vec(p3) + " ) " + std::string(material) +
           " " + axes + " 0 1 1";
}

// The material of each side of a box. West is -X, east +X, south -Y, north +Y.
struct BoxMaterials {
    std::string_view west = "wall";
    std::string_view east = "wall";
    std::string_view south = "wall";
    std::string_view north = "wall";
    std::string_view bottom = "wall";
    std::string_view top = "wall";
};

inline BoxMaterials allSides(std::string_view material) {
    return {material, material, material, material, material, material};
}

// One box brush: the line "{", six face lines, the line "}".
inline std::string boxBrush(glm::vec3 mins, glm::vec3 maxs, const BoxMaterials &materials = {}) {
    const glm::vec3 x(maxs.x - mins.x, 0.0f, 0.0f);
    const glm::vec3 y(0.0f, maxs.y - mins.y, 0.0f);
    const glm::vec3 z(0.0f, 0.0f, maxs.z - mins.z);
    // The normal of side(o, u, v) points along cross(u, v).
    const auto side = [](glm::vec3 o, glm::vec3 u, glm::vec3 v, std::string_view material) {
        return faceLine(o, o + v, o + u, material) + "\n";
    };
    return "{\n" + side(mins, z, y, materials.west) + side(maxs, -y, -z, materials.east) +
           side(mins, x, z, materials.south) + side(maxs, -z, -x, materials.north) +
           side(mins, y, x, materials.bottom) + side(maxs, -x, -y, materials.top) + "}\n";
}

using Keys = std::vector<std::pair<std::string_view, std::string>>;

// One entity: the line "{", the class, one line for each key, the brushes, the line "}".
inline std::string entity(std::string_view classname, const Keys &keys = {},
                          std::string_view brushes = "") {
    std::string text = "{\n\"classname\" \"" + std::string(classname) + "\"\n";
    for (const auto &[key, value] : keys) {
        text += "\"" + std::string(key) + "\" \"" + value + "\"\n";
    }
    text += brushes;
    text += "}\n";
    return text;
}

inline std::string spawn(glm::vec3 origin, float angle, int side) {
    return entity("spawn",
                  {{"origin", vec(origin)}, {"angle", num(angle)}, {"side", std::to_string(side)}});
}

// The text of a map, built entity by entity.
struct MapText {
    std::string text;

    // Appends one entity and returns the 1-based line of its "{".
    int add(std::string_view entityText) {
        const int line = 1 + static_cast<int>(std::count(text.begin(), text.end(), '\n'));
        text += entityText;
        return line;
    }
};

// The spawn points of one side, in the order of `spawns`. The position in the result is the
// spawn index.
inline std::vector<p341::SpawnPoint> spawnsOf(const p341::MapData &map, int side) {
    std::vector<p341::SpawnPoint> result;
    for (const p341::SpawnPoint &point : map.spawns) {
        if (point.side == side) {
            result.push_back(point);
        }
    }
    return result;
}

// Checks one result. The kind None means that the map loads.
inline void checkResult(const p341::MapResult &result, p341::MapErrorKind kind, int line) {
    CHECK(static_cast<int>(result.error) == static_cast<int>(kind));
    CHECK(result.line == line);
    if (kind == p341::MapErrorKind::None) {
        CHECK(result.ok);
        CHECK(result.message.empty());
        return;
    }
    CHECK_FALSE(result.ok);
    CHECK_FALSE(result.message.empty());
    if (line > 0) {
        const std::string prefix = "line " + std::to_string(line) + ": ";
        CHECK(result.message.substr(0, prefix.size()) == prefix);
    }
}

} // namespace map_text
