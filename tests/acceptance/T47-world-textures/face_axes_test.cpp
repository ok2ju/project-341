#include <doctest/doctest.h>

#include "acceptance/T06-player-movement/fixture_maps.h"
#include "map/map.h"
#include "render/material.h"
#include "render/world_mesh.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;

namespace {

constexpr float kTolerance = 0.001f;

// The cosine of the largest angle between the tangent and the growth of u, and between the
// bitangent and the growth of v. On the slopes below, the two growths are 19 degrees away from a
// right angle, so a pair at right angles can miss them by that much (cosine 0.947) and no more.
constexpr float kMinAlong = 0.9f;

bool isNear(float value, float target) { return glm::abs(value - target) <= kTolerance; }

bool isNear(glm::vec3 value, glm::vec3 target) {
    return glm::all(glm::lessThanEqual(glm::abs(value - target), glm::vec3(kTolerance)));
}

struct Axes {
    glm::vec3 u;
    glm::vec3 v;
};

// The world-axis projection of T08: the two world axes that are left when the axis that the face
// looks along most is taken away. The same axes serve both directions, so half of the faces are
// mirrored.
Axes projectionOf(glm::vec3 normal) {
    const glm::vec3 size = glm::abs(normal);
    if (size.z >= size.x && size.z >= size.y) {
        return {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}};
    }
    if (size.x >= size.y) {
        return {{0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
    }
    return {{1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
}

// A map with one brush that is drawn, away from the origin.
WorldMesh meshOf(const std::string &brush) {
    return buildWorldMesh(movement::parsed(movement::entity("worldspawn", "", brush) +
                                           movement::spawn({-512.0f, 0.0f, 24.0f}, 0.0f, 0) +
                                           movement::spawn({512.0f, 0.0f, 24.0f}, 180.0f, 1)));
}

const glm::vec3 kMins(16.0f, 48.0f, 80.0f);
const glm::vec3 kMaxs(272.0f, 240.0f, 208.0f);

// A pyramid with four faces. One is the slope through `a`, `b` and `c`, which looks away from
// `inside`. The other three lie on the planes X, Y and Z of `corner`.
std::string pyramid(glm::vec3 corner, glm::vec3 size) {
    const glm::vec3 x(size.x, 0.0f, 0.0f);
    const glm::vec3 y(0.0f, size.y, 0.0f);
    const glm::vec3 z(0.0f, 0.0f, size.z);
    return movement::brush({{corner, corner + y, corner + z},
                            {corner, corner + x, corner + z},
                            {corner, corner + x, corner + y},
                            {corner + x, corner + y, corner + z}},
                           corner + (size * 0.2f), "wall");
}

// How much u (`part` 0) or v (`part` 1) grows for each unit along each world axis in the face of
// this triangle, read from the mesh itself.
glm::vec3 growth(const WorldVertex *triangle, int part) {
    const glm::vec3 e1 = triangle[1].position - triangle[0].position;
    const glm::vec3 e2 = triangle[2].position - triangle[0].position;
    const float d1 = triangle[1].uv[part] - triangle[0].uv[part];
    const float d2 = triangle[2].uv[part] - triangle[0].uv[part];
    const glm::vec3 n = triangle[0].normal;
    return ((d1 * glm::cross(e2, n)) + (d2 * glm::cross(n, e1))) / glm::dot(n, glm::cross(e1, e2));
}

// The rules for every face: unit vectors at right angles, the tangent points where u grows and the
// bitangent where v grows. A pair that is turned inside the face fails.
void checkAxes(const WorldMesh &mesh) {
    REQUIRE(mesh.vertices.size() % 3 == 0U);
    for (std::size_t index = 0; index < mesh.vertices.size(); ++index) {
        const WorldVertex &vertex = mesh.vertices[index];
        CAPTURE(movement::vec(vertex.normal));
        CAPTURE(movement::vec(vertex.tangent));
        CAPTURE(movement::vec(vertex.bitangent));
        CHECK(isNear(glm::length(vertex.normal), 1.0f));
        CHECK(isNear(glm::length(vertex.tangent), 1.0f));
        CHECK(isNear(glm::length(vertex.bitangent), 1.0f));
        CHECK(isNear(glm::dot(vertex.tangent, vertex.normal), 0.0f));
        CHECK(isNear(glm::dot(vertex.bitangent, vertex.normal), 0.0f));
        CHECK(isNear(glm::dot(vertex.tangent, vertex.bitangent), 0.0f));

        const WorldVertex *triangle = &mesh.vertices[index - (index % 3)];
        const glm::vec3 growthU = growth(triangle, 0);
        const glm::vec3 growthV = growth(triangle, 1);
        REQUIRE(glm::length(growthU) > 0.0f);
        REQUIRE(glm::length(growthV) > 0.0f);
        CHECK(glm::dot(vertex.tangent, glm::normalize(growthU)) > kMinAlong);
        CHECK(glm::dot(vertex.bitangent, glm::normalize(growthV)) > kMinAlong);
    }
}

} // namespace

// Criterion A3, and the worry "a tangent or a bitangent that points against u or v on a mirrored
// face such as -X".
TEST_CASE("axes: the six faces of a box have the projection axes as tangent and bitangent") {
    const WorldMesh mesh = meshOf(movement::box(kMins, kMaxs, "wall"));

    checkAxes(mesh);
    const glm::vec3 normals[] = {{1.0f, 0.0f, 0.0f},  {-1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f},
                                 {0.0f, -1.0f, 0.0f}, {0.0f, 0.0f, 1.0f},  {0.0f, 0.0f, -1.0f}};
    for (const glm::vec3 normal : normals) {
        CAPTURE(movement::vec(normal));
        const Axes axes = projectionOf(normal);
        int found = 0;
        for (const WorldVertex &vertex : mesh.vertices) {
            if (!isNear(vertex.normal, normal)) {
                continue;
            }
            ++found;
            // PLAN 10: the two projection axes of a face are its tangent and its bitangent.
            CHECK(isNear(vertex.tangent, axes.u));
            CHECK(isNear(vertex.bitangent, axes.v));
        }
        CHECK(found == 6); // two triangles
    }
}

// Criterion A3, and the worry "or on a slope". Each slope leans along all three axes, so its
// projected axes are not at right angles by themselves.
TEST_CASE("axes: a slope has its tangent and its bitangent in the face, along u and v") {
    struct Row {
        std::string_view looksAlong; // the largest part of the normal of the slope
        glm::vec3 size;              // of the pyramid. The normal is 1 / size, at unit length
    };
    const Row rows[] = {
        {"+Z", {256.0f, 192.0f, 128.0f}},   {"-Z", {-256.0f, 192.0f, -128.0f}},
        {"+X", {128.0f, -256.0f, 192.0f}},  {"-X", {-128.0f, 192.0f, 256.0f}},
        {"+Y", {-192.0f, 128.0f, -256.0f}}, {"-Y", {256.0f, -128.0f, 192.0f}},
    };
    for (const Row &row : rows) {
        CAPTURE(row.looksAlong);
        const WorldMesh mesh = meshOf(pyramid(kMins, row.size));

        const glm::vec3 slope = glm::normalize(1.0f / row.size);
        int found = 0;
        for (const WorldVertex &vertex : mesh.vertices) {
            found += isNear(vertex.normal, slope) ? 1 : 0;
        }
        CHECK(found == 3); // one triangle
        checkAxes(mesh);
    }
}

// Criterion R3 (PLAN 10, decision 228). The slope of the pyramid is part of it.
TEST_CASE("axes: uv is the place along the projection axes divided by the repeat size") {
    struct Row {
        Material material;
        std::string_view name;
    };
    const Row rows[] = {{Material::Floor, "floor"},
                        {Material::Wall, "wall"},
                        {Material::Trim, "trim"},
                        {Material::Pad, "pad"},
                        {Material::Zone, "zone"}};
    std::vector<WorldMesh> meshes;
    for (const Row &row : rows) {
        meshes.push_back(meshOf(movement::box(kMins, kMaxs, row.name)));
    }
    meshes.push_back(meshOf(pyramid(kMins, {256.0f, 192.0f, 128.0f})));

    for (const WorldMesh &mesh : meshes) {
        REQUIRE(mesh.batches.size() == 1U);
        const MaterialRow &material = materialRow(mesh.batches[0].material);
        CAPTURE(material.name);
        REQUIRE(material.repeatUnits > 0.0f);
        for (const WorldVertex &vertex : mesh.vertices) {
            CAPTURE(movement::vec(vertex.position));
            CAPTURE(movement::vec(vertex.normal));
            const Axes axes = projectionOf(vertex.normal);
            CHECK(isNear(vertex.uv.x, glm::dot(vertex.position, axes.u) / material.repeatUnits));
            CHECK(isNear(vertex.uv.y, glm::dot(vertex.position, axes.v) / material.repeatUnits));
        }
    }
}
