#include <doctest/doctest.h>

#include "map/map.h"

#include "map_text.h"

#include <glm/glm.hpp>

#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;
using namespace map_text;

namespace {

const glm::vec3 kBoxMins(-64.0f, -32.0f, 0.0f);
const glm::vec3 kBoxMaxs(64.0f, 32.0f, 128.0f);

// One worldspawn with one box. Each side of the box has its own material.
std::string boxMap() {
    return entity("worldspawn", {},
                  boxBrush(kBoxMins, kBoxMaxs,
                           {.west = "wall",
                            .east = "trim",
                            .south = "pad",
                            .north = "zone",
                            .bottom = "floor",
                            .top = "sky"}));
}

// The three points of the slope face line of the wedge.
const glm::vec3 kSlopeP1(0.0f, -128.0f, 0.0f);
const glm::vec3 kSlopeP2(0.0f, 128.0f, 0.0f);
const glm::vec3 kSlopeP3(256.0f, -128.0f, 128.0f);

const glm::vec3 kWedgeMins(0.0f, -128.0f, 0.0f);
const glm::vec3 kWedgeMaxs(256.0f, 128.0f, 128.0f);
// A point inside the wedge, more than 30 units from every face.
const glm::vec3 kWedgeInside(200.0f, 0.0f, 32.0f);

// One worldspawn with one wedge: a ramp that rises along +X from Z 0 at X 0 to Z 128 at X 256,
// from Y -128 to Y 128. Each face has its own material.
std::string wedgeMap() {
    std::string brush = "{\n";
    brush += faceLine({0, -128, 0}, {256, -128, 0}, {0, 128, 0}, "floor") + "\n";      // bottom
    brush += faceLine({256, -128, 0}, {256, -128, 128}, {256, 128, 0}, "wall") + "\n"; // high end
    brush += faceLine({0, -128, 0}, {0, -128, 128}, {256, -128, 0}, "pad") + "\n";     // south
    brush += faceLine({0, 128, 0}, {256, 128, 0}, {0, 128, 128}, "zone") + "\n";       // north
    brush += faceLine(kSlopeP1, kSlopeP2, kSlopeP3, "trim") + "\n";                    // slope
    brush += "}\n";
    return entity("worldspawn", {}, brush);
}

glm::vec3 slopeNormal() {
    return glm::normalize(glm::cross(kSlopeP3 - kSlopeP1, kSlopeP2 - kSlopeP1));
}

// The index of the one face whose plane normal is `normal`. -1 when no face or more than one
// face has that normal.
int faceWithNormal(const Brush &brush, glm::vec3 normal) {
    int found = -1;
    int count = 0;
    for (std::size_t i = 0; i < brush.faces.size() && i < brush.planes.size(); ++i) {
        if (near(brush.planes[i].normal, normal, 0.001f)) {
            found = static_cast<int>(i);
            ++count;
        }
    }
    return count == 1 ? found : -1;
}

std::vector<glm::vec3> distinctVertices(const Brush &brush) {
    std::vector<glm::vec3> distinct;
    for (const Face &face : brush.faces) {
        for (const glm::vec3 &vertex : face.vertices) {
            bool known = false;
            for (const glm::vec3 &other : distinct) {
                known = known || near(vertex, other);
            }
            if (!known) {
                distinct.push_back(vertex);
            }
        }
    }
    return distinct;
}

// Checks the face with the outward normal `normal`: it exists once, it has `vertexCount`
// vertices on its plane, its vertices run counter-clockwise when seen from outside, and the
// point `inside` is behind its plane.
void checkFace(const Brush &brush, glm::vec3 normal, std::size_t vertexCount, glm::vec3 inside) {
    CAPTURE(vec(normal));
    const int index = faceWithNormal(brush, normal);
    REQUIRE(index >= 0);
    const Face &face = brush.faces[static_cast<std::size_t>(index)];
    const Plane &plane = brush.planes[static_cast<std::size_t>(index)];

    CHECK(glm::dot(plane.normal, inside) < plane.dist - 1.0f);
    REQUIRE(face.vertices.size() == vertexCount);
    for (const glm::vec3 &vertex : face.vertices) {
        CHECK(std::abs(glm::dot(plane.normal, vertex) - plane.dist) <= 0.01f);
    }
    const glm::vec3 winding =
        glm::cross(face.vertices[1] - face.vertices[0], face.vertices[2] - face.vertices[0]);
    CHECK(glm::dot(winding, normal) > 0.0f);
}

std::string materialOf(const Brush &brush, glm::vec3 normal) {
    const int index = faceWithNormal(brush, normal);
    return index < 0 ? "no such face" : brush.faces[static_cast<std::size_t>(index)].material;
}

} // namespace

// Criterion A1.
TEST_CASE("brush: a box gives 6 faces and 8 vertices") {
    const MapResult result = parseMap(boxMap());
    REQUIRE(result.ok);
    REQUIRE(result.map.brushes.size() == 1);
    const Brush &brush = result.map.brushes[0];

    CHECK(brush.faces.size() == 6);
    CHECK(near(brush.mins, kBoxMins));
    CHECK(near(brush.maxs, kBoxMaxs));
    CHECK(near(result.map.mins, kBoxMins));
    CHECK(near(result.map.maxs, kBoxMaxs));

    const std::vector<glm::vec3> distinct = distinctVertices(brush);
    CHECK(distinct.size() == 8);
    for (int corner = 0; corner < 8; ++corner) {
        const glm::vec3 expected((corner & 1) != 0 ? kBoxMaxs.x : kBoxMins.x,
                                 (corner & 2) != 0 ? kBoxMaxs.y : kBoxMins.y,
                                 (corner & 4) != 0 ? kBoxMaxs.z : kBoxMins.z);
        CAPTURE(vec(expected));
        bool found = false;
        for (const glm::vec3 &vertex : distinct) {
            found = found || near(vertex, expected);
        }
        CHECK(found);
    }

    const glm::vec3 centre = (kBoxMins + kBoxMaxs) * 0.5f;
    for (int axis = 0; axis < 3; ++axis) {
        for (const float sign : {-1.0f, 1.0f}) {
            glm::vec3 normal(0.0f);
            normal[axis] = sign;
            checkFace(brush, normal, 4, centre);

            // Every vertex of the side lies on the bound of the box.
            const int index = faceWithNormal(brush, normal);
            REQUIRE(index >= 0);
            const float bound = sign > 0.0f ? kBoxMaxs[axis] : kBoxMins[axis];
            for (const glm::vec3 &vertex : brush.faces[static_cast<std::size_t>(index)].vertices) {
                CHECK(std::abs(vertex[axis] - bound) <= 0.01f);
            }
        }
    }
}

// Criterion A2.
TEST_CASE("brush: a ramp gives correct normals") {
    // The points of the slope face line give this normal by the formula of PLAN 7.
    const glm::vec3 slope = slopeNormal();
    REQUIRE(near(slope, glm::vec3(-1.0f, 0.0f, 2.0f) / std::sqrt(5.0f), 0.001f));

    const MapResult result = parseMap(wedgeMap());
    REQUIRE(result.ok);
    REQUIRE(result.map.brushes.size() == 1);
    const Brush &brush = result.map.brushes[0];

    CHECK(brush.faces.size() == 5);
    CHECK(distinctVertices(brush).size() == 6);
    CHECK(near(brush.mins, kWedgeMins));
    CHECK(near(brush.maxs, kWedgeMaxs));

    checkFace(brush, slope, 4, kWedgeInside);
    checkFace(brush, {0.0f, 0.0f, -1.0f}, 4, kWedgeInside);
    checkFace(brush, {1.0f, 0.0f, 0.0f}, 4, kWedgeInside);
    checkFace(brush, {0.0f, -1.0f, 0.0f}, 3, kWedgeInside);
    checkFace(brush, {0.0f, 1.0f, 0.0f}, 3, kWedgeInside);
}

// Criterion R1.
TEST_CASE("brush: the material of a face is the texture name of its face line") {
    const MapResult box = parseMap(boxMap());
    REQUIRE(box.ok);
    REQUIRE(box.map.brushes.size() == 1);
    CHECK(materialOf(box.map.brushes[0], {-1.0f, 0.0f, 0.0f}) == "wall");
    CHECK(materialOf(box.map.brushes[0], {1.0f, 0.0f, 0.0f}) == "trim");
    CHECK(materialOf(box.map.brushes[0], {0.0f, -1.0f, 0.0f}) == "pad");
    CHECK(materialOf(box.map.brushes[0], {0.0f, 1.0f, 0.0f}) == "zone");
    CHECK(materialOf(box.map.brushes[0], {0.0f, 0.0f, -1.0f}) == "floor");
    CHECK(materialOf(box.map.brushes[0], {0.0f, 0.0f, 1.0f}) == "sky");

    const MapResult wedge = parseMap(wedgeMap());
    REQUIRE(wedge.ok);
    REQUIRE(wedge.map.brushes.size() == 1);
    CHECK(materialOf(wedge.map.brushes[0], slopeNormal()) == "trim");
    CHECK(materialOf(wedge.map.brushes[0], {0.0f, 0.0f, -1.0f}) == "floor");
    CHECK(materialOf(wedge.map.brushes[0], {1.0f, 0.0f, 0.0f}) == "wall");
    CHECK(materialOf(wedge.map.brushes[0], {0.0f, -1.0f, 0.0f}) == "pad");
    CHECK(materialOf(wedge.map.brushes[0], {0.0f, 1.0f, 0.0f}) == "zone");
}
