#include <doctest/doctest.h>

#include "acceptance/T04-map-loading/map_text.h"
#include "map/map.h"
#include "render/lighting.h"
#include "render/material.h"
#include "render/world_mesh.h"

#include <glm/glm.hpp>

#include <cmath>
#include <cstddef>
#include <limits>
#include <string>

using namespace p341;
using map_text::allSides;
using map_text::boxBrush;
using map_text::entity;

namespace {

const float kClipTolerance = 0.001f; // plan.md: the tolerance of a clip value

MapData arena() {
    const MapResult result = loadMap(P341_ASSET_DIR "/maps/arena01.map");
    REQUIRE(result.ok);
    return result.map;
}

MapData parsed(const std::string &text) {
    const MapResult result = parseMap(text);
    REQUIRE(result.ok);
    return result.map;
}

// A floor with a wall on its east edge. It is not centred on the origin and no two sides of its
// bounds are equal.
std::string smallMapText() {
    return entity("worldspawn", {},
                  boxBrush({-96.0f, 64.0f, -32.0f}, {416.0f, 320.0f, 0.0f}, allSides("floor")) +
                      boxBrush({352.0f, 64.0f, 0.0f}, {416.0f, 320.0f, 224.0f}, allSides("wall")));
}

// The place of a world position in the shadow map: clip x, y and z.
glm::vec3 clip(const glm::mat4 &matrix, glm::vec3 point) {
    const glm::vec4 position = matrix * glm::vec4(point, 1.0f);
    return glm::vec3(position) / position.w;
}

// False also for a value that is not a number.
bool isInClip(glm::vec3 position) {
    return glm::all(glm::lessThanEqual(glm::abs(position), glm::vec3(1.0f + kClipTolerance)));
}

// Corner 0 to 7 of a box.
glm::vec3 corner(glm::vec3 mins, glm::vec3 maxs, int index) {
    return {(index & 1) != 0 ? maxs.x : mins.x, (index & 2) != 0 ? maxs.y : mins.y,
            (index & 4) != 0 ? maxs.z : mins.z};
}

} // namespace

// Criterion R1.
TEST_CASE("shadow map: it holds every vertex of the map and fits the bounds tightly (table: "
          "arena01 and a small map)") {
    CHECK(kShadowMapSize == 2048);

    struct Row {
        const char *name;
        MapData map;
    };
    const Row rows[] = {{"arena01", arena()}, {"small map", parsed(smallMapText())}};
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const MapData &map = row.map;
        const glm::mat4 matrix = sunShadowMatrix(map.mins, map.maxs);

        // Nothing is cut off: every vertex that is drawn, and each corner of the bounds.
        const WorldMesh mesh = buildWorldMesh(map);
        REQUIRE_FALSE(mesh.vertices.empty());
        std::size_t outside = 0;
        glm::vec3 firstOutside(0.0f);
        for (const WorldVertex &vertex : mesh.vertices) {
            if (!isInClip(clip(matrix, vertex.position))) {
                firstOutside = outside == 0 ? vertex.position : firstOutside;
                ++outside;
            }
        }
        CAPTURE(firstOutside.x);
        CAPTURE(firstOutside.y);
        CAPTURE(firstOutside.z);
        CHECK(outside == 0);

        // Nothing is wasted: the bounds plus the margin fill the shadow map on each axis.
        glm::vec3 lowest(std::numeric_limits<float>::infinity());
        glm::vec3 highest(-std::numeric_limits<float>::infinity());
        for (int index = 0; index < 8; ++index) {
            CAPTURE(index);
            CHECK(isInClip(clip(matrix, corner(map.mins, map.maxs, index))));
            const glm::vec3 grown =
                clip(matrix, corner(map.mins - kShadowMargin, map.maxs + kShadowMargin, index));
            lowest = glm::min(lowest, grown);
            highest = glm::max(highest, grown);
        }
        for (int axis = 0; axis < 3; ++axis) {
            CAPTURE(axis);
            CHECK(std::abs(lowest[axis] + 1.0f) <= kClipTolerance);
            CHECK(std::abs(highest[axis] - 1.0f) <= kClipTolerance);
        }
    }
}

// Criterion R2.
TEST_CASE("shadow map: a point nearer to the sun keeps its place and has the smaller depth (3 "
          "points of arena01)") {
    CHECK(kSunDirection.z > 0.0f);

    const MapData map = arena();
    const glm::mat4 matrix = sunShadowMatrix(map.mins, map.maxs);
    const glm::vec3 towardSun = glm::normalize(kSunDirection) * 100.0f;
    const glm::vec3 points[] = {map.mins, (map.mins + map.maxs) * 0.5f, map.maxs};
    for (const glm::vec3 point : points) {
        CAPTURE(point.x);
        CAPTURE(point.y);
        CAPTURE(point.z);
        const glm::vec3 base = clip(matrix, point);
        const glm::vec3 raised = clip(matrix, point + towardSun);
        CHECK(std::abs(raised.x - base.x) <= kClipTolerance);
        CHECK(std::abs(raised.y - base.y) <= kClipTolerance);
        CHECK(raised.z < base.z - kClipTolerance);
    }
}

// Criterion R2.
TEST_CASE("shadow map: a map with no brush gives a finite matrix") {
    const MapData map = parsed(entity("worldspawn"));
    REQUIRE(map.brushes.empty());
    REQUIRE(map.mins == map.maxs);

    const glm::mat4 matrix = sunShadowMatrix(map.mins, map.maxs);
    for (int column = 0; column < 4; ++column) {
        for (int row = 0; row < 4; ++row) {
            CAPTURE(column);
            CAPTURE(row);
            CHECK(std::isfinite(matrix[column][row]));
        }
    }
    CHECK(isInClip(clip(matrix, map.mins)));
}

// Criterion R3.
TEST_CASE("casters: a sky brush above a floor adds no vertex to the mesh") {
    const float floorTop = 0.0f;
    const MapData map = parsed(entity(
        "worldspawn", {},
        boxBrush({-256.0f, -256.0f, -16.0f}, {256.0f, 256.0f, floorTop}, allSides("floor")) +
            boxBrush({-256.0f, -256.0f, 256.0f}, {256.0f, 256.0f, 272.0f}, allSides("sky"))));
    REQUIRE(map.brushes.size() == 2);

    const WorldMesh mesh = buildWorldMesh(map);
    CHECK(mesh.vertices.size() == 36); // the floor box alone: 6 faces of 2 triangles
    for (const WorldVertex &vertex : mesh.vertices) {
        CHECK(vertex.position.z <= floorTop + 0.01f);
    }
}

// Criterion R3.
TEST_CASE("casters: the zone casts no shadow and every other material casts one") {
    CHECK_FALSE(castsShadow(Material::Zone));
    CHECK(castsShadow(Material::Floor));
    CHECK(castsShadow(Material::Wall));
    CHECK(castsShadow(Material::Trim));
    CHECK(castsShadow(Material::Pad));
}
