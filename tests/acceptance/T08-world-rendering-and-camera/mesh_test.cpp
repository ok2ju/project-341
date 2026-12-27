#include <doctest/doctest.h>

#include "map/map.h"
#include "render/material.h"
#include "render/world_mesh.h"

#include "scene.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;

namespace {

const std::size_t kMaxBatches = 20; // the ticket: at most 20 batches

struct Triangle {
    glm::vec3 a;
    glm::vec3 b;
    glm::vec3 c;
    glm::vec3 normal; // of the plane of its face
};

struct Box {
    glm::vec3 mins;
    glm::vec3 maxs;
};

bool isInside(const Box &box, glm::vec3 point) {
    return glm::all(glm::greaterThanEqual(point, box.mins - scene::kTolerance)) &&
           glm::all(glm::lessThanEqual(point, box.maxs + scene::kTolerance));
}

// The box with the upright edge at `maxs` cut off halfway along X and Y: 7 faces. The top and the
// bottom have 5 vertices each, so the brush has 16 triangles. No fixture or game map has a face
// with more than 4 vertices.
std::string cutBox(const Box &box, std::string_view material) {
    const glm::vec3 x(box.maxs.x - box.mins.x, 0.0f, 0.0f);
    const glm::vec3 y(0.0f, box.maxs.y - box.mins.y, 0.0f);
    const glm::vec3 z(0.0f, 0.0f, box.maxs.z - box.mins.z);
    return movement::brush({{box.mins, box.mins + y, box.mins + z},
                            {box.mins, box.mins + x, box.mins + z},
                            {box.mins, box.mins + x, box.mins + y},
                            {box.maxs, box.maxs - y, box.maxs - z},
                            {box.maxs, box.maxs - x, box.maxs - z},
                            {box.maxs, box.maxs - x, box.maxs - y},
                            {box.maxs - x * 0.5f, box.maxs - y * 0.5f, box.maxs - x * 0.5f - z}},
                           (box.mins + box.maxs) * 0.5f, material);
}

// The triangles that the map asks for: the fan from vertex 0 of every face that is not `sky`, over
// `brushes`, `zone` and the jump pad volumes.
std::vector<Triangle> expectedTriangles(const MapData &map) {
    std::vector<const Brush *> drawn;
    for (const Brush &brush : map.brushes) {
        drawn.push_back(&brush);
    }
    if (map.zone.has_value()) {
        drawn.push_back(&*map.zone);
    }
    for (const PushTrigger &trigger : map.pushTriggers) {
        drawn.push_back(&trigger.volume);
    }

    std::vector<Triangle> triangles;
    for (const Brush *brush : drawn) {
        for (std::size_t f = 0; f < brush->faces.size(); ++f) {
            const Face &face = brush->faces[f];
            if (face.material == "sky") {
                continue;
            }
            for (std::size_t i = 1; i + 1 < face.vertices.size(); ++i) {
                triangles.push_back({face.vertices[0], face.vertices[i], face.vertices[i + 1],
                                     brush->planes[f].normal});
            }
        }
    }
    return triangles;
}

// Every triangle of the mesh is one expected triangle with its vertex order and its normal, and
// each expected triangle is drawn once: no face is missing, doubled or inside out.
void checkTriangles(const WorldMesh &mesh, std::vector<Triangle> expected) {
    REQUIRE(mesh.vertices.size() == expected.size() * 3);

    int insideOut = 0;
    int notExpected = 0;
    for (std::size_t first = 0; first < mesh.vertices.size(); first += 3) {
        const WorldVertex &a = mesh.vertices[first];
        const WorldVertex &b = mesh.vertices[first + 1];
        const WorldVertex &c = mesh.vertices[first + 2];

        const glm::vec3 facing =
            glm::normalize(glm::cross(b.position - a.position, c.position - a.position));
        if (!scene::isNear(a.normal, facing) || !scene::isNear(b.normal, facing) ||
            !scene::isNear(c.normal, facing)) {
            ++insideOut;
        }

        const auto match = std::find_if(expected.begin(), expected.end(), [&](const Triangle &t) {
            return scene::isNear(t.a, a.position) && scene::isNear(t.b, b.position) &&
                   scene::isNear(t.c, c.position) && scene::isNear(t.normal, a.normal);
        });
        if (match == expected.end()) {
            ++notExpected;
        } else {
            expected.erase(match);
        }
    }
    CHECK(insideOut == 0);
    CHECK(notExpected == 0);
}

// The batch rules of plan.md: `Material` order, each material at most once, none empty, and the
// ranges cover the vertices exactly once.
void checkBatches(const WorldMesh &mesh) {
    std::vector<int> uses(mesh.vertices.size(), 0);
    for (std::size_t i = 0; i < mesh.batches.size(); ++i) {
        const WorldBatch &batch = mesh.batches[i];
        CAPTURE(i);
        if (i > 0) {
            CHECK(mesh.batches[i - 1].material < batch.material);
        }
        CHECK(batch.vertexCount > 0);
        CHECK(batch.vertexCount % 3 == 0);
        REQUIRE(batch.firstVertex >= 0);
        REQUIRE(batch.vertexCount >= 0);
        const std::size_t first = static_cast<std::size_t>(batch.firstVertex);
        const std::size_t end = first + static_cast<std::size_t>(batch.vertexCount);
        REQUIRE(end <= mesh.vertices.size());
        for (std::size_t vertex = first; vertex < end; ++vertex) {
            ++uses[vertex];
        }
    }
    CHECK(std::count(uses.begin(), uses.end(), 1) ==
          static_cast<std::ptrdiff_t>(mesh.vertices.size()));
}

using Texel = std::array<std::uint8_t, 4>;

Texel texelAt(const std::vector<std::uint8_t> &pixels, int row, int column) {
    const std::size_t first = static_cast<std::size_t>((row * kGridTextureSize + column) * 4);
    return {pixels[first], pixels[first + 1], pixels[first + 2], pixels[first + 3]};
}

} // namespace

// Criterion A2 (decision 121), and the worry "a face is missing, doubled or inside out" on the
// real map.
TEST_CASE(
    "mesh: arena01 gives at most 20 batches and n - 2 triangles for each face that is not sky") {
    const MapData map = movement::arenaMap();
    const std::vector<Triangle> expected = expectedTriangles(map);

    const WorldMesh mesh = buildWorldMesh(map);

    CHECK(mesh.batches.size() >= 1U);
    CHECK(mesh.batches.size() <= kMaxBatches);
    CHECK(mesh.vertices.size() == expected.size() * 3);
    checkBatches(mesh);
    checkTriangles(mesh, expected);
}

// Criterion R6, and the worries "a face is missing, doubled or inside out" and "a sky face is
// drawn".
TEST_CASE("mesh: a fixture map gives one batch per material and no sky face") {
    // No box touches the sky box.
    const Box floorBox{{-512.0f, -512.0f, -16.0f}, {512.0f, 512.0f, 0.0f}};
    const Box fooBox{{-300.0f, -300.0f, 0.0f}, {-200.0f, -200.0f, 64.0f}};
    const Box trimBox{{200.0f, -300.0f, 0.0f},
                      {300.0f, -200.0f, 64.0f}}; // the bounds of the cut box
    const Box skyBox{{-512.0f, -512.0f, 256.0f}, {512.0f, 512.0f, 272.0f}};
    const Box zoneBox{{-64.0f, -64.0f, 0.0f}, {64.0f, 64.0f, 128.0f}};
    const Box padBox{{200.0f, 200.0f, 0.0f}, {264.0f, 264.0f, 16.0f}};
    const MapData map = movement::parsed(
        movement::entity("worldspawn", "",
                         movement::box(floorBox.mins, floorBox.maxs, "floor") +
                             movement::box(fooBox.mins, fooBox.maxs, "foo") +
                             cutBox(trimBox, "trim") +
                             movement::box(skyBox.mins, skyBox.maxs, "sky")) +
        movement::spawn({-400.0f, 0.0f, 24.0f}, 0.0f, 0) +
        movement::spawn({400.0f, 0.0f, 24.0f}, 180.0f, 1) +
        movement::entity("zone", "", movement::box(zoneBox.mins, zoneBox.maxs, "zone")) +
        movement::jumpPad(padBox.mins, padBox.maxs, {232.0f, 232.0f, 200.0f}));
    REQUIRE(map.zone.has_value());
    REQUIRE(map.pushTriggers.size() == 1U);

    const WorldMesh mesh = buildWorldMesh(map);

    // The unknown material `foo` is drawn as `Wall`. A box is 6 faces of 2 triangles.
    struct Row {
        Material material;
        Box box;
        int triangles;
    };
    const Row rows[] = {
        {Material::Floor, floorBox, 12}, {Material::Wall, fooBox, 12},
        {Material::Trim, trimBox, 16},   {Material::Pad, padBox, 12},
        {Material::Zone, zoneBox, 12},
    };
    REQUIRE(mesh.batches.size() == std::size(rows));
    checkBatches(mesh);
    for (std::size_t i = 0; i < std::size(rows); ++i) {
        CAPTURE(i);
        const WorldBatch &batch = mesh.batches[i];
        CHECK(batch.material == rows[i].material);
        CHECK(batch.vertexCount == rows[i].triangles * 3);
        int outside = 0;
        for (int v = batch.firstVertex; v < batch.firstVertex + batch.vertexCount; ++v) {
            outside +=
                isInside(rows[i].box, mesh.vertices[static_cast<std::size_t>(v)].position) ? 0 : 1;
        }
        CHECK(outside == 0);
    }

    const auto onSky =
        std::count_if(mesh.vertices.begin(), mesh.vertices.end(),
                      [&](const WorldVertex &v) { return isInside(skyBox, v.position); });
    CHECK(onSky == 0);

    checkTriangles(mesh, expectedTriangles(map));
}

// Criterion R7.
TEST_CASE("materials: each name gives its material and each material its own grid texture") {
    struct Row {
        std::string_view name;
        std::optional<Material> material;
    };
    const Row rows[] = {
        {"floor", Material::Floor}, {"wall", Material::Wall}, {"trim", Material::Trim},
        {"pad", Material::Pad},     {"zone", Material::Zone}, {"sky", std::nullopt},
        {"foo", Material::Wall},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        CHECK(materialOf(row.name) == row.material);
    }

    const Material materials[] = {Material::Floor, Material::Wall, Material::Trim, Material::Pad,
                                  Material::Zone};
    CHECK(std::size(materials) == static_cast<std::size_t>(kMaterialCount));
    std::vector<Texel> bases;
    for (const Material material : materials) {
        CAPTURE(static_cast<int>(material));
        const std::vector<std::uint8_t> pixels = gridTexture(material);
        REQUIRE(pixels.size() == static_cast<std::size_t>(kGridTextureSize * kGridTextureSize * 4));

        // Row 0 and column 0 are the grid line. Every other texel is the base.
        const Texel line = texelAt(pixels, 0, 0);
        const Texel base = texelAt(pixels, 1, 1);
        CHECK(line != base);
        int wrong = 0;
        for (int row = 0; row < kGridTextureSize; ++row) {
            for (int column = 0; column < kGridTextureSize; ++column) {
                const Texel texel = texelAt(pixels, row, column);
                const Texel want = (row == 0 || column == 0) ? line : base;
                wrong += (texel == want && texel[3] == 255) ? 0 : 1;
            }
        }
        CHECK(wrong == 0);

        CHECK(std::find(bases.begin(), bases.end(), base) == bases.end());
        bases.push_back(base);
    }
}
