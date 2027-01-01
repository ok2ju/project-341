#include "guns.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cstddef>
#include <string>
#include <vector>

using namespace p341;

// Criterion A4, and the worry "normals that light the wrong side". The expected direction comes
// from two lines in the surface, so the test holds no second formula of the matrix.
TEST_CASE("normal matrix: a turned normal stands on the turned surface and looks out of its outer "
          "side (table: 5 transforms with 4 surfaces)") {
    const glm::mat4 one(1.0f);
    const glm::mat4 turn = glm::rotate(one, glm::radians(70.0f), glm::vec3(1.0f, 2.0f, -3.0f));
    struct Row {
        std::string name;
        glm::mat4 transform;
    };
    const std::vector<Row> rows = {
        {"no change", one},
        {"a turn", turn},
        {"a uniform scale", glm::scale(one, glm::vec3(0.4f))},
        {"a scale that differs by axis", glm::scale(one, glm::vec3(4.0f, 1.0f, 0.5f))},
        {"a turn after such a scale", glm::scale(turn, glm::vec3(4.0f, 1.0f, 0.5f))},
    };
    // Two lines in the surface. Their cross product looks to the outer side.
    struct Surface {
        glm::vec3 first;
        glm::vec3 second;
    };
    const std::vector<Surface> surfaces = {
        {{0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}},   // looks along +X
        {{0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}},   // looks along -Z
        {{-1.0f, 2.0f, 0.0f}, {-1.0f, 0.0f, 3.0f}}, // looks along (6, 3, 2)
        {{1.0f, 1.0f, 0.0f}, {0.0f, -1.0f, -2.0f}}, // looks along (-2, 2, -1)
    };

    for (const Row &row : rows) {
        CAPTURE(row.name);
        const glm::mat3 axes(row.transform);
        const glm::mat3 normals = normalMatrix(row.transform);
        for (const Surface &surface : surfaces) {
            const glm::vec3 outer = glm::normalize(glm::cross(surface.first, surface.second));
            CAPTURE(scene::text(outer));
            const glm::vec3 normal = normals * outer;
            REQUIRE(glm::length(normal) > 0.0f);
            const glm::vec3 direction = glm::normalize(normal);
            CHECK(scene::isNear(glm::dot(direction, glm::normalize(axes * surface.first)), 0.0f));
            CHECK(scene::isNear(glm::dot(direction, glm::normalize(axes * surface.second)), 0.0f));
            CHECK(glm::dot(direction, axes * outer) > 0.0f);
        }

        const glm::mat4 place = glm::translate(one, glm::vec3(300.0f, -200.0f, 50.0f));
        const glm::mat3 afterMove = normalMatrix(place * row.transform);
        for (int column = 0; column < 3; ++column) {
            CAPTURE(column);
            CHECK_NEAR(afterMove[column], normals[column]);
        }
    }
}

// The same worry, for the files of the guns and the whole way into the view. In the gun pack at
// most one triangle of a gun has normals against its front side.
TEST_CASE("weapon view: the surface of every gun has its front and its normals on the outer side") {
    for (const guns::Gun &gun : guns::all()) {
        CAPTURE(gun.look.modelFile);
        const glm::mat3 normals = normalMatrix(gun.toView);
        const guns::Bounds bounds = guns::boundsOf(guns::pointsOf(gun.model, gun.toView));
        const glm::vec3 inside = (bounds.mins + bounds.maxs) * 0.5f;
        int triangles = 0;
        int against = 0;
        float volume = 0.0f; // above 0 when the fronts look outwards
        for (const ModelMesh &mesh : gun.model.meshes) {
            for (std::size_t first = 0; first + 2 < mesh.indices.size(); first += 3) {
                const ModelVertex &a = mesh.vertices[mesh.indices[first]];
                const ModelVertex &b = mesh.vertices[mesh.indices[first + 1]];
                const ModelVertex &c = mesh.vertices[mesh.indices[first + 2]];
                const glm::vec3 corner = guns::moved(gun.toView, a.position);
                const glm::vec3 front = glm::cross(guns::moved(gun.toView, b.position) - corner,
                                                   guns::moved(gun.toView, c.position) - corner);
                const glm::vec3 normal = normals * (a.normal + b.normal + c.normal);
                ++triangles;
                against += glm::dot(front, normal) < 0.0f ? 1 : 0;
                volume += glm::dot(front, corner - inside);
            }
        }
        CAPTURE(triangles);
        CHECK(volume > 0.0f);
        CHECK(against * 100 < triangles);
    }
}
