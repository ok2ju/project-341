#include <doctest/doctest.h>

#include "app/options.h"

#include <string>
#include <string_view>
#include <vector>

using namespace p341;

// Decisions 177 and 186.
TEST_CASE("options: a partly numeric value and a missing map name are errors") {
    const std::vector<std::vector<std::string_view>> rows = {
        {"--team-size", "3x"}, {"--ticks", "12.5"},  {"--seed", "7 "},
        {"--map", ""},         {"--map", "--ticks"}, {"--map", "--ticks", "10"},
    };

    for (const std::vector<std::string_view> &args : rows) {
        const std::string flag(args[0]);
        const std::string value(args[1]);
        CAPTURE(flag);
        CAPTURE(value);

        const ParseResult result = parseArgs(args);

        CHECK_FALSE(result.ok);
        CAPTURE(result.message);
        CHECK(result.message.starts_with(flag + " needs "));
    }
}

// T23. --headless has no value, so it never takes the next argument, also when it is given twice.
TEST_CASE("options: --headless given twice takes no value") {
    const std::vector<std::string_view> args = {"--headless", "--headless", "--ticks", "10"};
    const ParseResult result = parseArgs(args);
    CAPTURE(result.message);
    CHECK(result.ok);
    CHECK(result.options.headless);
    CHECK(result.options.ticks == 10);
}

// T23. The message names --headless, also when only one of the two flags is there. The user would
// add the other one for nothing.
TEST_CASE("options: --headless with --screenshot or --size alone names --headless") {
    const std::vector<std::vector<std::string_view>> rows = {
        {"--headless", "--ticks", "10", "--screenshot", "a.png"},
        {"--headless", "--ticks", "10", "--size", "64x48"},
    };
    for (const std::vector<std::string_view> &args : rows) {
        const ParseResult result = parseArgs(args);
        CAPTURE(result.message);
        CHECK_FALSE(result.ok);
        CHECK(result.message.starts_with("--headless "));
    }
}

// T42. --version has no value. It is no match flag, so it does not start a match.
TEST_CASE("options: --version takes no value and is no match flag") {
    const std::vector<std::string_view> args = {"--version", "--ticks", "10"};
    const ParseResult result = parseArgs(args);
    REQUIRE(result.ok);
    CHECK(result.options.showVersion);
    CHECK(result.options.ticks == 10);
    CHECK_FALSE(result.options.matchFlag);
    CHECK_FALSE(parseArgs({}).options.showVersion);
}
