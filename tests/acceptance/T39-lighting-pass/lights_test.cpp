#include <doctest/doctest.h>

#include "acceptance/T04-map-loading/map_text.h"
#include "map/map.h"
#include "render/lighting.h"
#include "sim/trace.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

using namespace p341;
using map_text::entity;
using map_text::near;

namespace {

const std::size_t kSlots = static_cast<std::size_t>(kMaxLights);

// Light `index` of a test map, as its `light` entity holds it. No two lights share an origin, a
// part of the colour or a radius. Each part of a colour is from 0 to 255, and light 0 has a 255.
struct LightKeys {
    glm::ivec3 origin;
    glm::ivec3 color;
    int radius;
};

LightKeys keysOf(std::size_t index) {
    const int i = static_cast<int>(index);
    return {{(16 * i) + 1, (-8 * i) - 2, 32 + (4 * i)},
            {255 - (13 * i), 10 + (7 * i), 3 + (11 * i)},
            100 + (25 * i)};
}

// The same light as the map gives it: the colour is the entity value divided by 255.
PointLight lightOf(std::size_t index) {
    const LightKeys keys = keysOf(index);
    return {glm::vec3(keys.origin), glm::vec3(keys.color) / 255.0f,
            static_cast<float>(keys.radius)};
}

std::string numbers(glm::ivec3 v) {
    return std::to_string(v.x) + " " + std::to_string(v.y) + " " + std::to_string(v.z);
}

std::string mapWithLights(std::size_t count) {
    std::string text = entity("worldspawn");
    for (std::size_t index = 0; index < count; ++index) {
        const LightKeys keys = keysOf(index);
        text += entity("light", {{"origin", numbers(keys.origin)},
                                 {"color", numbers(keys.color)},
                                 {"radius", std::to_string(keys.radius)}});
    }
    return text;
}

// The first `count` slots hold light 0, 1, ... of `keysOf`, and each other slot is zero.
void checkUniforms(const LightUniforms &uniforms, std::size_t count) {
    CHECK(uniforms.count == static_cast<int>(count));
    for (std::size_t slot = 0; slot < kSlots; ++slot) {
        CAPTURE(slot);
        const glm::vec4 positionRadius = uniforms.positionRadius[slot];
        const glm::vec3 color = uniforms.color[slot];
        if (slot >= count) {
            CHECK(positionRadius == glm::vec4(0.0f));
            CHECK(color == glm::vec3(0.0f));
            continue;
        }
        const PointLight expected = lightOf(slot);
        CHECK(near(glm::vec3(positionRadius), expected.origin));
        CHECK(std::abs(positionRadius.w - expected.radius) <= 0.001f);
        CHECK(near(color, expected.color, 0.001f));
    }
}

} // namespace

// Criterion R4.
TEST_CASE("lights: each one arrives in file order with its own origin and radius and its colour "
          "from 0 to 1 (table: maps of 0 and 1 and 3 and kMaxLights lights)") {
    const std::size_t counts[] = {0, 1, 3, kSlots};
    for (const std::size_t count : counts) {
        CAPTURE(count);
        const MapResult result = parseMap(mapWithLights(count));
        REQUIRE(result.ok);
        REQUIRE(result.map.lights.size() == count);

        checkUniforms(lightUniforms(result.map.lights), count);
    }
}

// Criterion R4.
TEST_CASE("lights: one light more than kMaxLights is left out and the others stay as they are") {
    std::vector<PointLight> lights;
    for (std::size_t index = 0; index <= kSlots; ++index) {
        lights.push_back(lightOf(index));
    }
    REQUIRE(lights.size() == kSlots + 1);

    checkUniforms(lightUniforms(lights), kSlots);
}

// Criterion R5.
TEST_CASE("arena01: each light is in open space inside the map and has its twin under a half "
          "turn") {
    const MapResult result = loadMap(P341_ASSET_DIR "/maps/arena01.map");
    REQUIRE(result.ok);
    const MapData &map = result.map;
    REQUIRE_FALSE(map.lights.empty());
    REQUIRE(map.lights.size() <= kSlots);

    for (const PointLight &light : map.lights) {
        CAPTURE(light.origin.x);
        CAPTURE(light.origin.y);
        CAPTURE(light.origin.z);
        CHECK(light.radius > 0.0f);
        CHECK(glm::all(glm::greaterThanEqual(light.origin, map.mins)));
        CHECK(glm::all(glm::lessThanEqual(light.origin, map.maxs)));
        const Trace trace =
            traceBox(map, light.origin, light.origin, glm::vec3(0.0f), glm::vec3(0.0f));
        CHECK_FALSE(trace.startSolid);

        // The lights with the colour and the radius of this one that stand at `origin`.
        const auto countAt = [&](glm::vec3 origin) {
            return std::count_if(
                map.lights.begin(), map.lights.end(), [&](const PointLight &other) {
                    return near(other.origin, origin) && near(other.color, light.color, 0.001f) &&
                           std::abs(other.radius - light.radius) <= 0.001f;
                });
        };
        // As many twins as copies: a light that stands twice on one side needs two twins, or
        // that side gets more light. The light itself is one copy, so no twin gives 0 == 1.
        const glm::vec3 turned(-light.origin.x, -light.origin.y, light.origin.z);
        CHECK(countAt(turned) == countAt(light.origin));
    }
}
