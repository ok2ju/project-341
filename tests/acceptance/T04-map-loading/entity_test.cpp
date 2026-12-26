#include <doctest/doctest.h>

#include "core/log.h"
#include "map/map.h"

#include "map_text.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace p341;
using namespace map_text;

namespace {

const glm::vec3 kFloorMins(-512.0f, -512.0f, -16.0f);
const glm::vec3 kFloorMaxs(512.0f, 512.0f, 0.0f);

std::string worldWithFloor() {
    return entity("worldspawn", {}, boxBrush(kFloorMins, kFloorMaxs, allSides("floor")));
}

} // namespace

// Criterion R2.
TEST_CASE("entity: every class gives the values of its keys") {
    MapText map;
    map.add(worldWithFloor());
    map.add(spawn({-100.0f, 50.0f, 24.0f}, 90.0f, 1));
    map.add(entity("zone", {},
                   boxBrush({-64.0f, -48.0f, 0.0f}, {64.0f, 48.0f, 128.0f}, allSides("zone"))));
    map.add(entity("lane", {{"origin", "0 300 0"}}));
    map.add(entity("lane", {{"origin", "0 -300 0"}}));
    map.add(entity("trigger_push", {{"target", "up"}},
                   boxBrush({200.0f, 216.0f, 0.0f}, {264.0f, 280.0f, 8.0f}, allSides("pad"))));
    map.add(entity("target_position", {{"origin", "232 100 200"}, {"targetname", "up"}}));
    map.add(entity("light", {{"origin", "10 20 300"}, {"color", "255 128 0"}, {"radius", "400"}}));

    const MapResult result = parseMap(map.text);
    REQUIRE(result.ok);

    REQUIRE(result.map.spawns.size() == 1);
    CHECK(near(result.map.spawns[0].origin, {-100.0f, 50.0f, 24.0f}));
    CHECK(std::abs(result.map.spawns[0].angle - 90.0f) <= 0.001f);
    CHECK(result.map.spawns[0].side == 1);

    REQUIRE(result.map.zone.has_value());
    CHECK(near(result.map.zone->mins, {-64.0f, -48.0f, 0.0f}));
    CHECK(near(result.map.zone->maxs, {64.0f, 48.0f, 128.0f}));
    REQUIRE(result.map.zone->faces.size() == 6);
    CHECK(result.map.zone->faces[0].material == "zone");

    REQUIRE(result.map.lanePoints.size() == 2);
    CHECK(near(result.map.lanePoints[0], {0.0f, 300.0f, 0.0f}));
    CHECK(near(result.map.lanePoints[1], {0.0f, -300.0f, 0.0f}));

    REQUIRE(result.map.pushTriggers.size() == 1);
    CHECK(near(result.map.pushTriggers[0].volume.mins, {200.0f, 216.0f, 0.0f}));
    CHECK(near(result.map.pushTriggers[0].volume.maxs, {264.0f, 280.0f, 8.0f}));
    CHECK(result.map.pushTriggers[0].volume.faces.size() == 6);
    CHECK(near(result.map.pushTriggers[0].target, {232.0f, 100.0f, 200.0f}));

    REQUIRE(result.map.lights.size() == 1);
    CHECK(near(result.map.lights[0].origin, {10.0f, 20.0f, 300.0f}));
    CHECK(near(result.map.lights[0].color, {1.0f, 128.0f / 255.0f, 0.0f}, 0.001f));
    CHECK(std::abs(result.map.lights[0].radius - 400.0f) <= 0.001f);
}

// Criterion R3.
TEST_CASE("entity: spawn points and lane points keep the order of the file") {
    // The two sides are mixed, and no key is in rising order.
    MapText map;
    map.add(worldWithFloor());
    map.add(spawn({300.0f, 0.0f, 24.0f}, 180.0f, 1));
    map.add(spawn({-300.0f, 0.0f, 24.0f}, 10.0f, 0));
    map.add(entity("lane", {{"origin", "0 400 0"}}));
    map.add(spawn({300.0f, 100.0f, 24.0f}, 170.0f, 1));
    map.add(spawn({-300.0f, 100.0f, 24.0f}, 20.0f, 0));
    map.add(spawn({-300.0f, -100.0f, 24.0f}, 30.0f, 0));
    map.add(entity("lane", {{"origin", "0 -400 0"}}));

    const MapResult result = parseMap(map.text);
    REQUIRE(result.ok);

    const std::vector<SpawnPoint> west = spawnsOf(result.map, 0);
    REQUIRE(west.size() == 3);
    CHECK(near(west[0].origin, {-300.0f, 0.0f, 24.0f}));
    CHECK(near(west[1].origin, {-300.0f, 100.0f, 24.0f}));
    CHECK(near(west[2].origin, {-300.0f, -100.0f, 24.0f}));
    CHECK(std::abs(west[0].angle - 10.0f) <= 0.001f);
    CHECK(std::abs(west[1].angle - 20.0f) <= 0.001f);
    CHECK(std::abs(west[2].angle - 30.0f) <= 0.001f);

    const std::vector<SpawnPoint> east = spawnsOf(result.map, 1);
    REQUIRE(east.size() == 2);
    CHECK(near(east[0].origin, {300.0f, 0.0f, 24.0f}));
    CHECK(near(east[1].origin, {300.0f, 100.0f, 24.0f}));
    CHECK(std::abs(east[0].angle - 180.0f) <= 0.001f);
    CHECK(std::abs(east[1].angle - 170.0f) <= 0.001f);

    REQUIRE(result.map.lanePoints.size() == 2);
    CHECK(near(result.map.lanePoints[0], {0.0f, 400.0f, 0.0f}));
    CHECK(near(result.map.lanePoints[1], {0.0f, -400.0f, 0.0f}));
}

// Criterion R4.
TEST_CASE("entity: the zone brush and the trigger_push brush are not solid") {
    // Both volumes are outside the bounds of the floor.
    MapText map;
    map.add(worldWithFloor());
    map.add(
        entity("zone", {},
               boxBrush({1000.0f, 1000.0f, 0.0f}, {1128.0f, 1128.0f, 128.0f}, allSides("zone"))));
    map.add(entity("trigger_push", {{"target", "up"}},
                   boxBrush({-2000.0f, 0.0f, 0.0f}, {-1936.0f, 64.0f, 8.0f}, allSides("pad"))));
    map.add(entity("target_position", {{"origin", "-1968 32 300"}, {"targetname", "up"}}));

    const MapResult result = parseMap(map.text);
    REQUIRE(result.ok);
    CHECK(result.map.brushes.size() == 1);
    CHECK(near(result.map.mins, kFloorMins));
    CHECK(near(result.map.maxs, kFloorMaxs));
    CHECK(result.map.zone.has_value());
    CHECK(result.map.pushTriggers.size() == 1);
}

// Criterion R5.
TEST_CASE("entity: a map with only worldspawn loads") {
    const MapResult result = parseMap(entity("worldspawn"));
    checkResult(result, MapErrorKind::None, 0);
    CHECK(result.map.brushes.empty());
    CHECK(result.map.spawns.empty());
    CHECK_FALSE(result.map.zone.has_value());
    CHECK(result.map.lanePoints.empty());
    CHECK(result.map.pushTriggers.empty());
    CHECK(result.map.lights.empty());
}

// Criterion A7.
TEST_CASE("entity: an entity of an unknown class is skipped with a log line") {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "p341_T04_unknown_class_log.txt";
    const std::u8string utf8Path = path.u8string();
    REQUIRE(logOpenFile(std::string(utf8Path.begin(), utf8Path.end())));

    // The unknown entity stands between known ones and holds a brush of its own.
    MapText map;
    map.add(worldWithFloor());
    map.add(spawn({-100.0f, 0.0f, 24.0f}, 0.0f, 0));
    map.add(entity("unknown_thing", {{"origin", "1 2 3"}},
                   boxBrush({0.0f, 0.0f, 0.0f}, {64.0f, 64.0f, 64.0f})));
    map.add(spawn({100.0f, 0.0f, 24.0f}, 180.0f, 1));
    map.add(entity("zone", {},
                   boxBrush({-64.0f, 200.0f, 0.0f}, {64.0f, 328.0f, 128.0f}, allSides("zone"))));

    const MapResult result = parseMap(map.text);
    checkResult(result, MapErrorKind::None, 0);
    CHECK(result.map.brushes.size() == 1);
    REQUIRE(result.map.spawns.size() == 2);
    CHECK(near(result.map.spawns[0].origin, {-100.0f, 0.0f, 24.0f}));
    CHECK(near(result.map.spawns[1].origin, {100.0f, 0.0f, 24.0f}));
    CHECK(result.map.zone.has_value());

    int warnings = 0;
    std::ifstream file(path);
    std::string line;
    while (std::getline(file, line)) {
        if (line.starts_with("[warn] ") && line.find("unknown_thing") != std::string::npos) {
            ++warnings;
        }
    }
    CHECK(warnings == 1);
}
