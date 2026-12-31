#pragma once

#include "map/map.h"
#include "render/material.h"

#include <glm/glm.hpp>

#include <vector>

namespace p341 {

struct WorldVertex {
    glm::vec3 position{0.0f};
    glm::vec3 normal{0.0f};    // of the plane of the face
    glm::vec2 uv{0.0f};        // 1 is one repeat of the texture of the material
    glm::vec3 tangent{0.0f};   // in the face, where u grows. Zero for a box or a sphere
    glm::vec3 bitangent{0.0f}; // in the face, where v grows. Zero for a box or a sphere
};

// One draw call.
struct WorldBatch {
    Material material = Material::Wall;
    int firstVertex = 0;
    int vertexCount = 0;
};

struct WorldMesh {
    std::vector<WorldVertex> vertices; // three per triangle, counter-clockwise from outside
    std::vector<WorldBatch> batches;   // in `Material` order, one per material that the map uses
};

// The triangles of every face that is drawn: the solid brushes, the zone and the jump pads. Logs
// each unknown material name once.
WorldMesh buildWorldMesh(const MapData &map);

} // namespace p341
