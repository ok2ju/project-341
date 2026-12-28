#include <doctest/doctest.h>

#include "app/options.h"

#include <functional>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;

namespace {

using Args = std::vector<std::string_view>;

// The fields that T15 does not add.
void checkOtherFields(const Options &actual, const Options &expected) {
    CHECK(actual.map == expected.map);
    CHECK(actual.teamSize == expected.teamSize);
    CHECK(actual.solo == expected.solo);
    CHECK(actual.difficultyA == expected.difficultyA);
    CHECK(actual.difficultyB == expected.difficultyB);
    CHECK(actual.roundsToWin == expected.roundsToWin);
    CHECK(actual.seed == expected.seed);
    CHECK(actual.ticks == expected.ticks);
    CHECK(actual.quality == expected.quality);
}

std::string lineOf(const Args &args) {
    std::string line;
    for (const std::string_view arg : args) {
        line += line.empty() ? "" : " ";
        line += "[" + std::string(arg) + "]";
    }
    return line;
}

} // namespace

// Criterion R7, the accepted lines (PLAN 11 "Command line").
TEST_CASE("options: --screenshot and --size parse together in both orders and with other flags "
          "(table: 5 lines)") {
    const std::string largest = std::to_string(kMaxScreenshotSide);
    const std::string largestSize = largest + "x" + largest;
    struct Row {
        Args args;
        std::string file;
        int width;
        int height;
        std::function<void(Options &)> others; // applied to Options{} for the other fields
    };
    const std::vector<Row> rows = {
        {{"--screenshot", "out.png", "--size", "1280x720"}, "out.png", 1280, 720, [](Options &) {}},
        {{"--size", "3440x1440", "--screenshot", "shots/hud wide.png"},
         "shots/hud wide.png",
         3440,
         1440,
         [](Options &) {}},
        {{"--ticks", "11800", "--screenshot", "hud.png", "--seed", "1", "--size", "2560x1440",
          "--map", "fixture_map"},
         "hud.png",
         2560,
         1440,
         [](Options &o) {
             o.ticks = 11800;
             o.seed = 1;
             o.map = "fixture_map";
         }},
        {{"--screenshot", "a.png", "--size", "1x1"}, "a.png", 1, 1, [](Options &) {}},
        {{"--screenshot", "a.png", "--size", largestSize},
         "a.png",
         kMaxScreenshotSide,
         kMaxScreenshotSide,
         [](Options &) {}},
    };

    for (const Row &row : rows) {
        const std::string line = lineOf(row.args);
        CAPTURE(line);
        Options expected;
        row.others(expected);

        const ParseResult result = parseArgs(row.args);

        CHECK(result.ok);
        CHECK(result.message == "");
        REQUIRE(result.options.screenshot.has_value());
        CHECK(*result.options.screenshot == row.file);
        REQUIRE(result.options.size.has_value());
        CHECK(result.options.size->width == row.width);
        CHECK(result.options.size->height == row.height);
        checkOtherFields(result.options, expected);
    }
}

// Criterion R7, the lines with neither flag: both fields are empty.
TEST_CASE("options: without --screenshot and --size both fields are empty") {
    for (const Args &args : {Args{}, Args{"--ticks", "5", "--seed", "1"}}) {
        const std::string line = lineOf(args);
        CAPTURE(line);

        const ParseResult result = parseArgs(args);

        CHECK(result.ok);
        CHECK_FALSE(result.options.screenshot.has_value());
        CHECK_FALSE(result.options.size.has_value());
    }
}

// Criterion R7, the refused lines, and the worries "--screenshot passes without --size" and "a
// size like 0x720 or 1280X720 or 1280x720x1 passes". The message names the flag that is wrong.
TEST_CASE("options: one flag without the other or a bad file or a bad size is an error that "
          "names the flag (table: 16 lines)") {
    const std::string tooLarge = std::to_string(kMaxScreenshotSide + 1);
    const std::string tooWide = tooLarge + "x720";
    const std::string tooHigh = "1280x" + tooLarge;
    struct Row {
        Args args;
        std::string flag;
    };
    std::vector<Row> rows = {
        {{"--screenshot", "out.png"}, "--screenshot"},
        {{"--size", "1280x720"}, "--size"},
        {{"--ticks", "5", "--size", "1280x720"}, "--size"},
        {{"--screenshot", "--size", "1280x720"}, "--screenshot"},
        {{"--screenshot", "", "--size", "1280x720"}, "--screenshot"},
    };
    for (const std::string_view size :
         {std::string_view("1280"), std::string_view("1280x"), std::string_view("x720"),
          std::string_view("0x720"), std::string_view("1280x0"), std::string_view(tooWide),
          std::string_view(tooHigh), std::string_view("1280X720"), std::string_view("1280x720x1"),
          std::string_view("-1x720"), std::string_view("1280 x720")}) {
        rows.push_back({{"--screenshot", "out.png", "--size", size}, "--size"});
    }
    REQUIRE(rows.size() == 16U);

    for (const Row &row : rows) {
        const std::string line = lineOf(row.args);
        CAPTURE(line);

        const ParseResult result = parseArgs(row.args);

        CHECK_FALSE(result.ok);
        CHECK_MESSAGE(result.message.find(row.flag) != std::string::npos,
                      "the message \"" << result.message << "\" does not name " << row.flag);
    }
}
