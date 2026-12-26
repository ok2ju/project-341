#include <doctest/doctest.h>

#include "map/map.h"

#include "collision_maps.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

using namespace p341;
using namespace collision;

// Criterion R6. A bevel plane touches its brush and never cuts it.
TEST_CASE("planes: every plane holds its brush and each world axis has a plane") {
    struct Row {
        const char *name;
        MapData map;
    };
    const std::vector<Row> rows = {{"arena01", arenaMap()},
                                   {"ramp", rampMap()},
                                   {"pillar", pillarMap()},
                                   {"tetrahedron", tetrahedronMap()}};
    for (const Row &row : rows) {
        CAPTURE(row.name);
        for (std::size_t b = 0; b < row.map.brushes.size(); ++b) {
            CAPTURE(b);
            const Brush &brush = row.map.brushes[b];

            for (const Plane &plane : brush.planes) {
                CAPTURE(vec(plane.normal));
                CHECK(std::abs(glm::length(plane.normal) - 1.0f) <= 0.001f);
                float highest = -1.0e9f; // of the vertices, along the normal
                for (const Face &face : brush.faces) {
                    for (const glm::vec3 &vertex : face.vertices) {
                        highest = std::max(highest, glm::dot(plane.normal, vertex) - plane.dist);
                    }
                }
                CHECK(highest <= 0.01f);
            }

            for (int axis = 0; axis < 3; ++axis) {
                for (const float sign : {-1.0f, 1.0f}) {
                    glm::vec3 normal(0.0f);
                    normal[axis] = sign;
                    CAPTURE(vec(normal));
                    CHECK(std::ranges::any_of(brush.planes, [normal](const Plane &plane) {
                        return glm::distance(plane.normal, normal) <= 0.001f;
                    }));
                }
            }

            // Decision 195: the face planes stay in front, in the order of the faces.
            REQUIRE(brush.planes.size() >= brush.faces.size());
            for (std::size_t i = 0; i < brush.faces.size(); ++i) {
                CAPTURE(i);
                for (const glm::vec3 &vertex : brush.faces[i].vertices) {
                    CHECK(std::abs(glm::dot(brush.planes[i].normal, vertex) -
                                   brush.planes[i].dist) <= 0.01f);
                }
            }
        }
    }
}
