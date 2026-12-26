#include <doctest/doctest.h>

#include "map/map.h"

#include "map_text.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;
using namespace map_text;

namespace {

// The six face lines of the box from (0, 0, 0) to (64, 64, 64).
const char *const kWest = "( 0 0 0 ) ( 0 64 0 ) ( 0 0 64 ) wall [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1";
const char *const kEast =
    "( 64 64 64 ) ( 64 64 0 ) ( 64 0 64 ) wall [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1";
const char *const kSouth = "( 0 0 0 ) ( 0 0 64 ) ( 64 0 0 ) wall [ 1 0 0 0 ] [ 0 0 -1 0 ] 0 1 1";
const char *const kNorth =
    "( 64 64 64 ) ( 0 64 64 ) ( 64 64 0 ) wall [ 1 0 0 0 ] [ 0 0 -1 0 ] 0 1 1";
const char *const kBottom = "( 0 0 0 ) ( 64 0 0 ) ( 0 64 0 ) floor [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1";
const char *const kTop = "( 64 64 64 ) ( 64 0 64 ) ( 0 64 64 ) sky [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1";

const char *const kWorld = "\"classname\" \"worldspawn\"";

// Line `i + 1` of the text is `lines[i]`.
std::string join(const std::vector<std::string_view> &lines) {
    std::string text;
    for (const std::string_view line : lines) {
        text += line;
        text += '\n';
    }
    return text;
}

// A copy with no spare bytes behind the text, so AddressSanitizer sees a read past the end.
MapResult parseExact(std::string_view text) {
    const std::vector<char> copy(text.begin(), text.end());
    return parseMap(std::string_view(copy.data(), copy.size()));
}

} // namespace

// Criterion A3.
TEST_CASE("broken: a broken file returns an error with the line of the fault") {
    // The face lines above are valid: the whole box loads.
    const MapResult whole =
        parseMap(join({"{", kWorld, "{", kWest, kEast, kSouth, kNorth, kBottom, kTop, "}", "}"}));
    REQUIRE(whole.ok);
    REQUIRE(whole.map.brushes.size() == 1);
    REQUIRE(whole.map.brushes[0].faces.size() == 6);

    struct Row {
        const char *name;
        std::vector<std::string_view> lines;
        MapErrorKind kind;
        int line;
    };
    const std::vector<Row> rows = {
        // The text ends inside an open "{": the line of that "{", the innermost one.
        {"unclosed entity", {"{", kWorld}, MapErrorKind::Syntax, 1},
        {"unclosed brush",
         {"{", kWorld, "{", kWest, kEast, kSouth, kNorth, kBottom, kTop},
         MapErrorKind::Syntax,
         3},
        // A comment line counts as a line.
        {"stray }", {"// Game: Generic", "{", kWorld, "}", "}"}, MapErrorKind::Syntax, 5},
        {"text outside braces",
         {"// Format: Valve", "{", kWorld, "}", "\"classname\" \"spawn\""},
         MapErrorKind::Syntax,
         5},
        {"face line with 2 points",
         {"{", kWorld, "{", kWest, kEast, kSouth, kNorth, kBottom,
          "( 64 64 64 ) ( 64 0 64 ) sky [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1", "}", "}"},
         MapErrorKind::Syntax,
         9},
        {"coordinate that is not a number",
         {"{", kWorld, "{", kWest, kEast, kSouth, kNorth, kBottom,
          "( 64 64 abc ) ( 64 0 64 ) ( 0 64 64 ) sky [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1", "}", "}"},
         MapErrorKind::Syntax,
         9},
        {"face line without [",
         {"{", kWorld, "{", kWest, kEast, kSouth, kNorth, kBottom,
          "( 64 64 64 ) ( 64 0 64 ) ( 0 64 64 ) sky 0 0 0 1 1", "}", "}"},
         MapErrorKind::Syntax,
         9},
        {"unterminated string", {"{", "\"classname\" \"worldspawn", "}"}, MapErrorKind::Syntax, 2},
        // One more face line in a whole box. Its three points are on one line.
        {"collinear points",
         {"{", kWorld, "{", kWest, kEast,
          "( 0 0 0 ) ( 16 0 0 ) ( 32 0 0 ) wall [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1", kSouth, kNorth,
          kBottom, kTop, "}", "}"},
         MapErrorKind::Brush,
         6},
        {"brush with 3 faces",
         {"{", kWorld, "{", kWest, kSouth, kBottom, "}", "}"},
         MapErrorKind::Brush,
         3},
        // The second brush has no top, so it is open upward.
        {"open brush",
         {"{", kWorld, "{", kWest, kEast, kSouth, kNorth, kBottom, kTop, "}", "{", kWest, kEast,
          kSouth, kNorth, kBottom, "}", "}"},
         MapErrorKind::Brush,
         11},
    };

    for (const Row &row : rows) {
        CAPTURE(row.name);
        checkResult(parseMap(join(row.lines)), row.kind, row.line);
    }
}

// Criterion A4. The debug preset runs with AddressSanitizer and UBSan, so a bad read fails here.
TEST_CASE("broken: every cut of a valid map and garbage text return without a crash") {
    const std::string world =
        entity("worldspawn", {}, boxBrush({-512.0f, -512.0f, -16.0f}, {512.0f, 512.0f, 0.0f}));
    std::string valid = world;
    valid += "// a comment between two entities\n";
    valid += spawn({-100.0f, 0.0f, 24.0f}, 0.0f, 0);
    valid += spawn({100.0f, 0.0f, 24.0f}, 180.0f, 1);
    valid += entity("zone", {},
                    boxBrush({-64.0f, -64.0f, 0.0f}, {64.0f, 64.0f, 128.0f}, allSides("zone")));
    valid += entity("lane", {{"origin", "0 300 0"}});
    valid += entity("lane", {{"origin", "0 -300 0"}});
    valid += entity("trigger_push", {{"target", "up"}},
                    boxBrush({200.0f, 200.0f, 0.0f}, {264.0f, 264.0f, 8.0f}, allSides("pad")));
    valid += entity("target_position", {{"origin", "232 100 200"}, {"targetname", "up"}});
    valid += entity("light", {{"origin", "0 0 300"}, {"color", "255 128 0"}, {"radius", "400"}});
    REQUIRE(parseExact(valid).ok);

    // `world` ends with "}" and a line end. A cut before that "}" leaves the worldspawn open.
    const std::size_t worldClosed = world.size() - 1;
    for (std::size_t length = 0; length <= valid.size(); ++length) {
        CAPTURE(length);
        const MapResult result = parseExact(std::string_view(valid).substr(0, length));
        CHECK(result.ok == (result.error == MapErrorKind::None));
        CHECK(result.ok == result.message.empty());
        if (length < worldClosed) {
            CHECK_FALSE(result.ok);
        }
    }

    struct Row {
        const char *name;
        std::string text;
        bool mustFail; // false: the plan does not say whether the text is an error
    };
    const std::string longNumber(400, '9');
    const std::vector<Row> rows = {
        {"empty text", "", true},
        {"one }", "}", true},
        {"four {", "{{{{", true},
        {"four (", "((((", true},
        {"one quote", "\"", true},
        {"a key with no value", "{ \"classname\" }", true},
        {"4096 {", std::string(4096, '{'), true},
        {"zero bytes in an entity", std::string("{\n\0\0\0\n}\n", 8), true},
        {"bytes that are not text", "\xff\xfe\xfd", true},
        {"a comment with no line end", "// only a comment", true},
        {"a number too large for a float",
         join({"{", kWorld, "{", kWest, kEast, kSouth, kNorth, kBottom,
               "( 64 64 1e999 ) ( 64 0 1e999 ) ( 0 64 1e999 ) sky [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1",
               "}", "}"}),
         false},
        {"a number with 400 digits",
         join({"{", kWorld, "{", kWest, kEast, kSouth, kNorth, kBottom,
               "( 64 64 " + longNumber +
                   " ) ( 64 0 64 ) ( 0 64 64 ) sky [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1",
               "}", "}"}),
         false},
        {"nan as a coordinate",
         join({"{", kWorld, "{", kWest, kEast, kSouth, kNorth, kBottom,
               "( 64 64 nan ) ( 64 0 nan ) ( 0 64 nan ) sky [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1", "}",
               "}"}),
         false},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const MapResult result = parseExact(row.text);
        CHECK(result.ok == (result.error == MapErrorKind::None));
        CHECK(result.ok == result.message.empty());
        if (row.mustFail) {
            CHECK_FALSE(result.ok);
        }
    }
}

// Criterion A5.
TEST_CASE("broken: a path with no file gives the File error") {
    checkResult(loadMap(P341_ASSET_DIR "/maps/no_such_map.map"), MapErrorKind::File, 0);
}
