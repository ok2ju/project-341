#pragma once

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace p341 {

// The static level (ADR 6.2) and its loader for TrenchBroom .map files in Valve 220 format (PLAN
// 7).

inline constexpr int kMaxSpawnsPerSide = 5;  // equals kMaxTeamSize; map cannot include sim
inline constexpr float kMinSpawnGap = 16.0f; // [tune] smallest gap of two spawn boxes
inline constexpr int kMaxLights = 16;
// A jump pad target is higher than the top of the pad volume plus this.
inline constexpr float kPushTargetClearance = 24.0f;
inline constexpr float kGridCellSize = 128.0f;
// The grid gets larger cells for a map that needs more than this (PLAN 7).
inline constexpr int kMaxGridCells = 1'048'576;   // 2^20. arena01 has about 5000
inline constexpr int kMaxGridEntries = 4'194'304; // 2^22, the brushes of all cells together

struct Plane { // dot(normal, p) == dist for a point p on the plane
    glm::vec3 normal{0.0f};
    float dist = 0.0f;
};

struct Face {
    std::string material;
    std::vector<glm::vec3> vertices; // 3 or more, counter-clockwise when seen from outside
};

struct Brush {
    // Each normal points out of the brush. planes[i] holds faces[i]. The bevel planes follow: they
    // touch the brush at an edge or a corner, and only the collision traces need them.
    std::vector<Plane> planes;
    std::vector<Face> faces;
    glm::vec3 mins{0.0f};
    glm::vec3 maxs{0.0f};
};

struct SpawnPoint {
    glm::vec3 origin{0.0f};
    float angle = 0.0f; // yaw in degrees
    int side = 0;       // the map side, 0 or 1. It is not a team
};

struct PushTrigger {
    Brush volume; // not solid
    glm::vec3 target{0.0f};
};

struct PointLight {
    glm::vec3 origin{0.0f};
    glm::vec3 color{0.0f}; // each part is 0 to 1
    float radius = 0.0f;
};

// The cells of a uniform grid over the bounds of `brushes`. Each cell lists the brushes whose
// bounds reach into it. Empty when the map has no brush.
struct CollisionGrid {
    glm::vec3 origin{0.0f};
    float cellSize = kGridCellSize; // doubled until the grid fits the two limits
    glm::ivec3 size{0};             // cells per axis
    // Cell c lists brushIndices[cellStart[c]] up to, not including, brushIndices[cellStart[c + 1]].
    std::vector<uint32_t> cellStart;
    std::vector<int> brushIndices; // of MapData::brushes, in rising order in each cell

    std::size_t cellIndex(glm::ivec3 cell) const {
        const int row = cell.y + (size.y * cell.z);
        const int index = cell.x + (size.x * row);
        return static_cast<std::size_t>(index);
    }
};

struct MapData {
    std::vector<Brush> brushes;            // solid convex brushes
    std::vector<SpawnPoint> spawns;        // file order, 0 to 5 per side
    std::optional<Brush> zone;             // the zone volume, not solid
    std::vector<glm::vec3> lanePoints;     // empty, or lane 0 then lane 2
    std::vector<PushTrigger> pushTriggers; // jump pad volume and its target position
    std::vector<PointLight> lights;
    CollisionGrid grid;
    glm::vec3 mins{0.0f}; // bounds of `brushes`
    glm::vec3 maxs{0.0f};
};

enum class MapErrorKind : uint8_t {
    None,
    File,   // the file does not open or read
    Syntax, // the text is not a Valve 220 map
    Brush,  // the planes of a brush do not close a solid
    Key,    // a key is missing or malformed, or an entity holds the wrong number of brushes
    WorldspawnCount,
    SpawnSide,
    SpawnCount,
    SpawnGap,
    ZoneCount,
    LaneCount,
    LightCount,
    PushTarget,
    PushTargetHeight,
};

struct MapResult {
    bool ok = false;
    MapErrorKind error = MapErrorKind::None;
    int line = 0;        // 1-based; 0 means no line
    std::string message; // empty when ok. Starts with "line <N>: " when `line` is not 0
    MapData map;         // empty when not ok
};

// Reads the file and calls parseMap. `path` is UTF-8.
MapResult loadMap(std::string_view path);

// Reads the text of one .map file. An entity of an unknown class is skipped with a log line.
MapResult parseMap(std::string_view text);

} // namespace p341
