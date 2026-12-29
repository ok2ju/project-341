#include <doctest/doctest.h>

#include "app/options.h"

#include <cstddef>
#include <cstdint>
#include <optional>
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

} // namespace

// Criterion R4. The flag has no value, so the flags around it keep theirs.
TEST_CASE("options: --headless takes no value and stands at any place") {
    struct Row {
        std::string line;
        bool headless;
        std::optional<std::int64_t> ticks;
        std::optional<std::uint64_t> seed;
        int teamSize;
        int difficultyA;
    };
    const std::vector<Row> rows = {
        {"", false, std::nullopt, std::nullopt, kDefaultTeamSize, kDefaultDifficulty},
        {"--ticks 100", false, 100, std::nullopt, kDefaultTeamSize, kDefaultDifficulty},
        {"--headless --ticks 100", true, 100, std::nullopt, kDefaultTeamSize, kDefaultDifficulty},
        {"--headless --ticks 0", true, 0, std::nullopt, kDefaultTeamSize, kDefaultDifficulty},
        {"--ticks 100 --headless", true, 100, std::nullopt, kDefaultTeamSize, kDefaultDifficulty},
        {"--ticks 100 --headless --seed 7", true, 100, 7, kDefaultTeamSize, kDefaultDifficulty},
        {"--team-size 2 --headless --skill-a 4 --ticks 100 --seed 7", true, 100, 7, 2, 4},
    };
    for (const Row &row : rows) {
        CAPTURE(row.line);
        const ParseResult result = parse(row.line);
        CAPTURE(result.message);
        CHECK(result.ok);
        CHECK(result.message == "");
        CHECK(result.options.headless == row.headless);
        CHECK(result.options.ticks == row.ticks);
        CHECK(result.options.seed == row.seed);
        CHECK(result.options.teamSize == row.teamSize);
        CHECK(result.options.difficultyA == row.difficultyA);
        CHECK(result.options.map == Options{}.map);
        CHECK_FALSE(result.options.solo);
    }
}

// Criterion R4. The flag itself is known, and each row parses without it. So the refusal comes from
// --headless and not from another error.
TEST_CASE("options: --headless without --ticks or with --bots 0 or --screenshot is an error") {
    struct Row {
        std::string line;
        std::string withoutHeadless;
    };
    CHECK(parse("--headless --ticks 100").ok);
    const std::vector<Row> rows = {
        {"--headless", ""},
        {"--headless --seed 7", "--seed 7"},
        {"--headless --ticks 100 --bots 0", "--ticks 100 --bots 0"},
        {"--bots 0 --ticks 100 --headless", "--bots 0 --ticks 100"},
        {"--headless --ticks 100 --screenshot shot.png --size 64x48",
         "--ticks 100 --screenshot shot.png --size 64x48"},
    };
    for (const Row &row : rows) {
        CAPTURE(row.line);
        CHECK(parse(row.withoutHeadless).ok);
        const ParseResult result = parse(row.line);
        CAPTURE(result.message);
        CHECK_FALSE(result.ok);
        CHECK(result.message.find("--headless") != std::string::npos);
        CHECK(result.message.find("unknown flag") == std::string::npos);
    }
}

// Criterion R4.
TEST_CASE("options: a value after --headless is an error that names the value") {
    const std::vector<std::string> lines = {"--headless 5", "--headless 5 --ticks 100",
                                            "--ticks 100 --headless 5"};
    for (const std::string &line : lines) {
        CAPTURE(line);
        const ParseResult result = parse(line);
        CAPTURE(result.message);
        CHECK_FALSE(result.ok);
        CHECK(result.message.find('5') != std::string::npos);
    }
}
