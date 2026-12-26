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
