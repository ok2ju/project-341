#include <doctest/doctest.h>

#include "app/headless.h"
#include "app/options.h"

#include "chain.h"

#include <chrono>
#include <cstdint>
#include <cstdio>

using namespace p341;

// Criterion A3, the [manual] timing check. The case passes on its printed line, not on exit 0
// (decision 174). Only the preset `timing` runs it, in release on the development Mac.

namespace {

constexpr std::int64_t kTicks = 75000;
constexpr double kTickLimitMs = 1.0; // PLAN 12, T23

// A build with assertions is not the build that the limit is for.
#ifdef NDEBUG
constexpr bool kReleaseBuild = true;
#else
constexpr bool kReleaseBuild = false;
#endif

} // namespace

TEST_CASE("timing: 99 percent of the ticks of ten bots on arena01 take 1.0 ms or less" *
          doctest::test_suite("timing")) {
    REQUIRE(kReleaseBuild);
    Options options;
    options.ticks = kTicks;
    const auto start = std::chrono::steady_clock::now();
    const HeadlessReport report = runs::run(options, P341_ASSET_DIR, 1);
    const std::chrono::duration<double, std::milli> wholeRun =
        std::chrono::steady_clock::now() - start;
    std::printf("tick_ms_p99=%.3f\n", report.tickMsP99);
    CHECK(report.ticks == kTicks); // the whole run was timed
    CHECK(report.invalid == 0);
    CHECK(report.kills[0] + report.kills[1] > 0);
    CHECK(report.tickMsP99 > 0.0);
    CHECK(report.tickMsP99 <= kTickLimitMs);

    // The times are milliseconds of this run. Half of the ticks take at most the 50 % time, 49 % at
    // most the 99 % time and the rest at most the maximum, so this sum is at least the time of all
    // ticks. Nearly the whole run is ticks. A time in seconds, or a percentile of a list that is
    // not sorted, would pass the limit above and gives a sum that is far too small.
    const double mostMs =
        static_cast<double>(kTicks) *
        (0.50 * report.tickMsP50 + 0.49 * report.tickMsP99 + 0.01 * report.tickMsMax);
    CAPTURE(mostMs);
    CHECK(mostMs >= wholeRun.count() / 2);
}
