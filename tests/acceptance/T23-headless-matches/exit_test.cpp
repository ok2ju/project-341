#include <doctest/doctest.h>

#include "app/headless.h"
#include "app/options.h"

#include "chain.h"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;
using runs::Chain;
using runs::kOwnDir;
using runs::kSeed;

namespace {

constexpr std::int64_t kTicks = 100;
constexpr std::size_t kLineCount = 14;    // PLAN 11
constexpr std::size_t kUntimedLines = 11; // the lines before the three times

// The lines of `text` without their '\n'. A text that does not end with '\n' fails.
std::vector<std::string> linesOf(const std::string &text) {
    CHECK(text.ends_with('\n'));
    std::vector<std::string> lines;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        lines.push_back(line);
    }
    return lines;
}

// True for `<key>=<digits>.<two digits>`.
bool isTime(std::string_view line, std::string_view key) {
    if (!line.starts_with(key)) {
        return false;
    }
    line.remove_prefix(key.size());
    const std::size_t dot = line.find('.');
    return dot != std::string_view::npos && dot > 0 && line.size() == dot + 3 &&
           line.find_first_not_of("0123456789.") == std::string_view::npos &&
           line.find('.', dot + 1) == std::string_view::npos;
}

// `text` is the report of `expected` and nothing else. The times differ between two runs, so the
// last three lines are checked by their form.
void checkReportText(const std::string &text, const HeadlessReport &expected) {
    const std::vector<std::string> lines = linesOf(text);
    const std::vector<std::string> wanted = linesOf(formatReport(expected));
    REQUIRE(lines.size() == kLineCount);
    REQUIRE(wanted.size() == kLineCount);
    for (std::size_t index = 0; index < kUntimedLines; ++index) {
        CHECK(lines[index] == wanted[index]);
    }
    CAPTURE(text);
    CHECK(isTime(lines[kUntimedLines], "tick_ms_p50="));
    CHECK(isTime(lines[kUntimedLines + 1], "tick_ms_p99="));
    CHECK(isTime(lines[kUntimedLines + 2], "tick_ms_max="));
}

} // namespace

// Criterion R3.
TEST_CASE("exit: a valid run returns 0 and writes the report only") {
    const Options options = runs::optionsOf("apart", 1, kTicks);
    Chain chain(options, kOwnDir, kSeed);
    for (std::int64_t tick = 0; tick < kTicks; ++tick) {
        chain.tick();
    }
    std::ostringstream out;
    CHECK(headlessMain(options, kOwnDir, kSeed, out) == 0);
    checkReportText(out.str(), chain.report());
}

// Criterion R3. On `buried` slot 0 starts inside a block: the match starts, and the first tick
// gives an invalid state.
TEST_CASE("exit: an invalid state stops the run and returns 1 after the report") {
    const Options options = runs::optionsOf("buried", 1, kTicks);
    Chain chain(options, kOwnDir, kSeed);
    chain.tick();
    const HeadlessReport expected = chain.report();
    REQUIRE(expected.invalid == 1);
    REQUIRE(expected.ticks == 1);

    runs::checkCounts(runs::run(options, kOwnDir, kSeed), expected);
    std::ostringstream out;
    CHECK(headlessMain(options, kOwnDir, kSeed, out) == 1);
    checkReportText(out.str(), expected);
}

// Criterion R3. `apart` has one spawn point per side, so it starts with one player per team only.
// The log goes to stderr (core/log.h): the failure is one `[error]` line that holds the message.
TEST_CASE("exit: a match that does not start returns 1 and writes nothing") {
    struct Row {
        std::string map;
        int teamSize;
    };
    for (const Row &row : {Row{"no_such_map", 1}, Row{"apart", 2}}) {
        CAPTURE(row.map);
        const Options options = runs::optionsOf(row.map, row.teamSize, kTicks);
        const HeadlessRun result = runHeadless(options, kOwnDir, kSeed);
        CHECK_FALSE(result.ok);
        CHECK(result.message != "");
        std::ostringstream out;
        std::ostringstream log;
        std::streambuf *const stderrBuffer = std::cerr.rdbuf(log.rdbuf());
        const int exitCode = headlessMain(options, kOwnDir, kSeed, out);
        std::cerr.rdbuf(stderrBuffer);
        CHECK(exitCode == 1);
        CHECK(out.str() == "");
        const std::string text = log.str();
        CAPTURE(text);
        const std::size_t error = text.find("[error] ");
        REQUIRE(error != std::string::npos);
        CHECK(text.find("[error] ", error + 1) == std::string::npos);
        CHECK(text.find(result.message, error) != std::string::npos);
    }
}
