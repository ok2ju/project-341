#include <doctest/doctest.h>

#include "map/map.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;

// The rules of the loader that no acceptance test of T04 covers (decisions 195 to 197).

namespace {

const std::string kWorld = "{\n\"classname\" \"worldspawn\"\n}\n";

// The six faces of the box from (0, 0, 0) to (64, 64, 64), and more faces in front of them.
std::string box(std::string_view more = "") {
    return "{\n" + std::string(more) +
           "( 0 0 0 ) ( 0 64 0 ) ( 0 0 64 ) wall [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1\n"
           "( 64 64 64 ) ( 64 64 0 ) ( 64 0 64 ) wall [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1\n"
           "( 0 0 0 ) ( 0 0 64 ) ( 64 0 0 ) wall [ 1 0 0 0 ] [ 0 0 -1 0 ] 0 1 1\n"
           "( 64 64 64 ) ( 0 64 64 ) ( 64 64 0 ) wall [ 1 0 0 0 ] [ 0 0 -1 0 ] 0 1 1\n"
           "( 0 0 0 ) ( 64 0 0 ) ( 0 64 0 ) wall [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1\n"
           "( 64 64 64 ) ( 64 0 64 ) ( 0 64 64 ) wall [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1\n"
           "}\n";
}

} // namespace

TEST_CASE("map: a missing or malformed key or a wrong brush count is a Key error") {
    const std::vector<std::string> entities = {
        R"("origin" "0 0 0")",
        R"("classname" "spawn" "side" "0" "angle" "0")",
        R"("classname" "spawn" "side" "0" "origin" "0 0 24")",
        R"("classname" "spawn" "side" "0" "origin" "0 0" "angle" "0")",
        R"("classname" "spawn" "side" "0" "origin" "0 0 24 1" "angle" "0")",
        R"("classname" "spawn" "side" "0" "origin" "0 0 24x" "angle" "0")",
        R"("classname" "spawn" "side" "0" "origin" "0 0 1e300" "angle" "0")",
        R"("classname" "spawn" "side" "0" "origin" "0 0 24 // 5" "angle" "0")",
        R"("classname" "spawn" "side" "0" "origin" "0 0 24" "angle" "nan")",
        R"("classname" "lane")",
        R"("classname" "zone")",
        R"("classname" "zone" )" + box() + box(),
        R"("classname" "trigger_push" "target" "up")",
        R"("classname" "trigger_push" )" + box(),
        R"("classname" "target_position" "origin" "0 0 0")",
        R"("classname" "target_position" "targetname" "up")",
        R"("classname" "light" "origin" "0 0 0" "color" "255 255 255")",
        R"("classname" "light" "origin" "0 0 0" "color" "255 255 255" "radius" "0")",
        R"("classname" "light" "origin" "0 0 0" "color" "255 255 256" "radius" "1")",
        R"("classname" "light" "origin" "0 0 0" "color" "255 255 0.5" "radius" "1")",
        R"("classname" "light" "origin" "0 0 0" "color" "255 255" "radius" "1")",
    };
    for (const std::string &entity : entities) {
        CAPTURE(entity);
        const MapResult result = parseMap(kWorld + "{\n" + entity + "\n}\n");
        CHECK(static_cast<int>(result.error) == static_cast<int>(MapErrorKind::Key));
        CHECK(result.line == 4);
    }
}

TEST_CASE("map: a plane that adds no face to a brush is dropped") {
    const std::vector<std::string_view> rows = {
        // Repeats the west side.
        "( 0 8 8 ) ( 0 64 8 ) ( 0 8 64 ) trim [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1\n",
        // Parallel to the west side, outside the box.
        "( -8 0 0 ) ( -8 64 0 ) ( -8 0 64 ) trim [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1\n",
        // Touches the box along its south-west edge only.
        "( 0 0 0 ) ( -8 8 0 ) ( 0 0 64 ) trim [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1\n",
    };
    for (const std::string_view row : rows) {
        CAPTURE(row);
        const MapResult result = parseMap("{\n\"classname\" \"worldspawn\"\n" + box(row) + "}\n");
        CAPTURE(result.message);
        REQUIRE(result.ok);
        const Brush &brush = result.map.brushes.at(0);
        CHECK(brush.faces.size() == 6);
        CHECK(brush.maxs == glm::vec3(64.0f));
        for (const Face &face : brush.faces) {
            CHECK(face.vertices.size() == 4);
        }
    }
}

TEST_CASE("map: a file with CRLF line ends loads with the same line numbers") {
    CHECK(parseMap("{\r\n\"classname\" \"worldspawn\"\r\n}\r\n").ok);
    CHECK(parseMap("// a comment\r\n{\r\n\"classname\"\r\n}\r\n").line == 4);
}

TEST_CASE("map: the first of two equal keys or targetnames counts") {
    const MapResult result = parseMap(
        kWorld + "{\n\"classname\" \"trigger_push\" \"target\" \"up\"\n" + box() + "}\n" + R"(
{ "classname" "target_position" "targetname" "up" "origin" "1 2 300" "origin" "1 2 400" }
{ "classname" "target_position" "targetname" "up" "origin" "1 2 500" }
)");
    CAPTURE(result.message);
    REQUIRE(result.ok);
    REQUIRE(result.map.pushTriggers.size() == 1);
    CHECK(result.map.pushTriggers[0].target == glm::vec3(1.0f, 2.0f, 300.0f));
}

TEST_CASE("map: a brush in a spawn is ignored") {
    const MapResult result = parseMap(
        kWorld + "{\n" + R"("classname" "spawn" "side" "0" "origin" "0 0 24" "angle" "0")" + "\n" +
        box() + "}\n");
    CAPTURE(result.message);
    REQUIRE(result.ok);
    CHECK(result.map.spawns.size() == 1);
    CHECK(result.map.brushes.empty());
}

TEST_CASE("map: a closed brush past the world limit is a Brush error") {
    // The box from (0, 0, 0) to (size, size, size).
    const auto load = [](std::string_view size) {
        std::string brush = box();
        for (std::size_t at = brush.find("64"); at != std::string::npos;
             at = brush.find("64", at + size.size())) {
            brush.replace(at, 2, size);
        }
        return parseMap("{\n\"classname\" \"worldspawn\"\n" + brush + "}\n");
    };
    CHECK(load("65536").ok);
    const MapResult result = load("65537");
    CHECK(static_cast<int>(result.error) == static_cast<int>(MapErrorKind::Brush));
    CHECK(result.line == 3);
}

TEST_CASE("map: a folder in place of the map file is a File error") {
    const MapResult result = loadMap(P341_SUPPORT_MAP_DIR);
    CHECK(static_cast<int>(result.error) == static_cast<int>(MapErrorKind::File));
    CHECK(result.line == 0);
}
