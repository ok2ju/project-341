#include <doctest/doctest.h>

#include "app/options.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;

namespace {

// Splits a command line at each space and parses it. "" gives no argument.
ParseResult parse(std::string_view line) {
    std::vector<std::string_view> args;
    while (!line.empty()) {
        const std::size_t space = line.find(' ');
        args.push_back(line.substr(0, space));
        line.remove_prefix(space == std::string_view::npos ? line.size() : space + 1);
    }
    return parseArgs(args);
}

void checkSame(const Options &actual, const Options &expected) {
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

} // namespace

// Criterion 4.
TEST_CASE("options: each flag parses to its value and no flag gives the defaults") {
    struct Row {
        const char *line;
        std::function<void(Options &)> change; // applied to Options{} to get the expected result
    };
    const std::vector<Row> rows = {
        {"", [](Options &) {}},
        {"--map fixture_map", [](Options &o) { o.map = "fixture_map"; }},
        {"--team-size 3", [](Options &o) { o.teamSize = 3; }},
        {"--bots 0", [](Options &o) { o.solo = true; }},
        {"--skill 2", [](Options &o) { o.difficultyA = o.difficultyB = 2; }},
        {"--skill-a 4", [](Options &o) { o.difficultyA = 4; }},
        {"--skill-b 5", [](Options &o) { o.difficultyB = 5; }},
        {"--rounds 9", [](Options &o) { o.roundsToWin = 9; }},
        {"--seed 0", [](Options &o) { o.seed = 0; }},
        {"--seed 18446744073709551615",
         [](Options &o) { o.seed = std::numeric_limits<uint64_t>::max(); }},
        {"--ticks 0", [](Options &o) { o.ticks = 0; }},
        {"--ticks 1250", [](Options &o) { o.ticks = 1250; }},
        {"--quality low", [](Options &o) { o.quality = Quality::Low; }},
        {"--quality high", [](Options &o) { o.quality = Quality::High; }},
    };

    for (const Row &row : rows) {
        CAPTURE(row.line);
        Options expected;
        row.change(expected);

        const ParseResult result = parse(row.line);

        CHECK(result.ok);
        CHECK(result.message == "");
        checkSame(result.options, expected);
    }
}

// Criterion 5.
TEST_CASE("options: a bad value or an unknown flag is an error that names the flag") {
    struct Row {
        const char *line;
        const char *flag;
    };
    const std::vector<Row> rows = {
        {"--team-size 0", "--team-size"},
        {"--team-size 6", "--team-size"},
        {"--bots 1", "--bots"},
        {"--skill 0", "--skill"},
        {"--skill 6", "--skill"},
        {"--skill-a 6", "--skill-a"},
        {"--skill-b 0", "--skill-b"},
        {"--rounds 0", "--rounds"},
        {"--seed -1", "--seed"},
        {"--ticks -1", "--ticks"},
        {"--quality medium", "--quality"},
        {"--team-size x", "--team-size"},
        {"--map", "--map"},
        {"--no-such-flag", "--no-such-flag"},
    };

    for (const Row &row : rows) {
        CAPTURE(row.line);

        const ParseResult result = parse(row.line);

        CHECK_FALSE(result.ok);
        CAPTURE(result.message);
        CHECK(result.message.find(row.flag) != std::string::npos);
    }
}

// Criterion 6, and the worry "a later --skill replaces --skill-a".
TEST_CASE("options: --skill-a and --skill-b win over --skill in every order") {
    struct Row {
        const char *line;
        int difficultyA;
        int difficultyB;
    };
    const std::vector<Row> rows = {
        {"--skill 2 --skill-a 4", 4, 2},
        {"--skill-a 4 --skill 2", 4, 2},
        {"--skill-b 5 --skill 2 --skill-a 4", 4, 5},
    };

    for (const Row &row : rows) {
        CAPTURE(row.line);

        const ParseResult result = parse(row.line);

        REQUIRE(result.ok);
        CHECK(result.options.difficultyA == row.difficultyA);
        CHECK(result.options.difficultyB == row.difficultyB);
    }
}
