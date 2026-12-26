#include <doctest/doctest.h>

#include "map/map.h"

#include "map_text.h"

#include <cmath>
#include <set>
#include <string>
#include <string_view>

using namespace p341;
using namespace map_text;

// Criterion A8.
TEST_CASE("maps: arena01 has 5 spawn points per side and 1 zone and 2 lane points and 1 jump pad") {
    const MapResult result = loadMap(P341_ASSET_DIR "/maps/arena01.map");
    CAPTURE(result.message);
    REQUIRE(result.ok);
    CHECK(spawnsOf(result.map, 0).size() == 5);
    CHECK(spawnsOf(result.map, 1).size() == 5);
    CHECK(result.map.spawns.size() == 10);
    CHECK(result.map.zone.has_value());
    CHECK(result.map.lanePoints.size() == 2);
    CHECK(result.map.pushTriggers.size() == 1);
}

// Criterion R6.
TEST_CASE("maps: every face of arena01 has a material of PLAN 7") {
    const MapResult result = loadMap(P341_ASSET_DIR "/maps/arena01.map");
    CAPTURE(result.message);
    REQUIRE(result.ok);
    REQUIRE_FALSE(result.map.brushes.empty());
    REQUIRE(result.map.zone.has_value());
    REQUIRE(result.map.pushTriggers.size() == 1);

    const std::set<std::string_view> known = {"floor", "wall", "trim", "pad", "zone", "sky"};
    const auto checkBrush = [&known](const Brush &brush) {
        CHECK_FALSE(brush.faces.empty());
        for (const Face &face : brush.faces) {
            CAPTURE(face.material);
            CHECK(known.contains(face.material));
        }
    };
    for (const Brush &brush : result.map.brushes) {
        checkBrush(brush);
    }
    checkBrush(*result.map.zone);
    checkBrush(result.map.pushTriggers[0].volume);
}

// Criterion R7.
TEST_CASE("maps: boost01 has 2 spawn points per side and one block 96 high") {
    const MapResult result = loadMap(P341_ASSET_DIR "/maps/boost01.map");
    CAPTURE(result.message);
    REQUIRE(result.ok);
    CHECK(spawnsOf(result.map, 0).size() == 2);
    CHECK(spawnsOf(result.map, 1).size() == 2);

    int blocks = 0;
    for (const Brush &brush : result.map.brushes) {
        if (std::abs(brush.mins.z) <= 0.01f && std::abs(brush.maxs.z - 96.0f) <= 0.01f) {
            ++blocks;
        }
    }
    CHECK(blocks == 1);
}

// Criterion R8.
TEST_CASE("maps: the shared fixture maps load with a spawn point on each side") {
    for (const char *name : {"flat.map", "ramp.map"}) {
        CAPTURE(name);
        const MapResult result = loadMap(std::string(P341_SUPPORT_MAP_DIR) + "/" + name);
        CAPTURE(result.message);
        REQUIRE(result.ok);
        CHECK_FALSE(result.map.brushes.empty());
        CHECK_FALSE(spawnsOf(result.map, 0).empty());
        CHECK_FALSE(spawnsOf(result.map, 1).empty());
    }
}
