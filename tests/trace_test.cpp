#include <doctest/doctest.h>

#include "map/map.h"
#include "sim/trace.h"

#include <glm/glm.hpp>

#include <string>
#include <vector>

using namespace p341;

// The limits of the collision grid, which no acceptance test of T05 covers (decision 204).

namespace {

// The box from `low` to `high` on every axis.
std::string cube(int low, int high) {
    const std::string l = " " + std::to_string(low) + " ";
    const std::string h = " " + std::to_string(high) + " ";
    const auto face = [](const std::string &a, const std::string &b, const std::string &c) {
        return "(" + a + ") (" + b + ") (" + c + ") wall [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1\n";
    };
    return "{\n" + face(l + l + l, l + h + l, l + l + h) + face(h + h + h, h + h + l, h + l + h) +
           face(l + l + l, l + l + h, h + l + l) + face(h + h + h, l + h + h, h + h + l) +
           face(l + l + l, h + l + l, l + h + l) + face(h + h + h, h + l + h, l + h + h) + "}\n";
}

} // namespace

TEST_CASE("trace: a map at the world limit gives the same results as a test of every brush") {
    const MapResult result = parseMap("{\n\"classname\" \"worldspawn\"\n" + cube(-65536, -65472) +
                                      cube(-64, 64) + cube(65472, 65536) + "}\n");
    CAPTURE(result.message);
    REQUIRE(result.ok);
    const MapData &map = result.map;

    struct Row {
        glm::vec3 from;
        glm::vec3 to;
        int brush;
    };
    const std::vector<Row> rows = {
        {{-60000.0f, 0.0f, 0.0f}, {60000.0f, 0.0f, 0.0f}, 1},
        {{60000.0f, 60000.0f, 60000.0f}, {65500.0f, 65500.0f, 65500.0f}, 2},
        {{100.0f, 100.0f, 100.0f}, {-65500.0f, -65500.0f, -65500.0f}, 1},
        {{-100.0f, -100.0f, -100.0f}, {-65500.0f, -65500.0f, -65500.0f}, 0},
        {{-60000.0f, 200.0f, 0.0f}, {60000.0f, 200.0f, 0.0f}, -1},
    };
    for (const Row &row : rows) {
        CAPTURE(row.brush);
        const glm::vec3 mins(-15.0f, -15.0f, -24.0f);
        const glm::vec3 maxs(15.0f, 15.0f, 32.0f);
        const Trace grid = traceBox(map, row.from, row.to, mins, maxs);
        const Trace all = traceBoxBruteForce(map, row.from, row.to, mins, maxs);
        CHECK(grid.brush == row.brush);
        CHECK(all.brush == row.brush);
        CHECK(grid.fraction == all.fraction);
        CHECK(grid.normal == all.normal);
    }
}

// With cells of 128 units each brush fills 101 x 101 x 101 of them. The lists of all cells would
// then hold more than 2^32 entries.
TEST_CASE("trace: a map of many large brushes that overlap loads and gives a trace") {
    constexpr int kBrushCount = 4200;
    const std::string brush = cube(-6460, 6460);
    std::string text = "{\n\"classname\" \"worldspawn\"\n";
    for (int i = 0; i < kBrushCount; ++i) {
        text += brush;
    }
    const MapResult result = parseMap(text + "}\n");
    CAPTURE(result.message);
    REQUIRE(result.ok);

    const glm::vec3 ray(0.0f);
    const Trace trace = traceBox(result.map, {0.0f, 0.0f, 7000.0f}, {0.0f, 0.0f, 0.0f}, ray, ray);
    CHECK(trace.brush == 0);
    CHECK(trace.normal == glm::vec3(0.0f, 0.0f, 1.0f));
}
