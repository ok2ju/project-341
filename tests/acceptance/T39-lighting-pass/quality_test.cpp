#include <doctest/doctest.h>

#include "app/options.h"
#include "app/settings.h"
#include "render/lighting.h"

#include <string_view>
#include <vector>

using namespace p341;

// Criterion A1.
TEST_CASE("quality: low has no shadow pass and high has one") {
    CHECK_FALSE(renderPasses(Quality::Low).shadow);
    CHECK(renderPasses(Quality::High).shadow);
}

// Criterion R6.
TEST_CASE("quality: the flag wins over the setting and the setting counts with no flag (table: 3 "
          "command lines and 2 settings)") {
    struct Row {
        std::string_view flag; // the value of --quality. Empty: the flag is absent
        Quality setting;
        Quality expected;
    };
    const Row rows[] = {
        {"", Quality::Low, Quality::Low},      {"", Quality::High, Quality::High},
        {"low", Quality::Low, Quality::Low},   {"low", Quality::High, Quality::Low},
        {"high", Quality::Low, Quality::High}, {"high", Quality::High, Quality::High},
    };
    for (const Row &row : rows) {
        CAPTURE(row.flag);
        CAPTURE(static_cast<int>(row.setting));
        std::vector<std::string_view> args;
        if (!row.flag.empty()) {
            args = {"--quality", row.flag};
        }
        const ParseResult parsed = parseArgs(args);
        REQUIRE(parsed.ok);
        Settings settings;
        settings.quality = row.setting;

        CHECK(activeQuality(parsed.options, settings) == row.expected);
    }

    // The defaults of both, and the flag over the default settings.
    CHECK(activeQuality(Options{}, Settings{}) == Quality::High);
    const std::vector<std::string_view> low = {"--quality", "low"};
    const ParseResult parsed = parseArgs(low);
    REQUIRE(parsed.ok);
    CHECK(activeQuality(parsed.options, Settings{}) == Quality::Low);
}
