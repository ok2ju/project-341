#pragma once

#include "app/options.h"
#include "sim/limits.h"

#include <array>
#include <cstdint>
#include <iosfwd>
#include <span>
#include <string>
#include <string_view>

namespace p341 {

// The report of a headless run (PLAN 11). The counts include the last match, also when it did not
// end.
struct HeadlessReport {
    int64_t ticks = 0;                        // that ran
    uint64_t hash = 0;                        // of the world after the last tick
    std::string winners;                      // 'a' or 'b' for each finished match, in order
    std::array<int64_t, kTeamCount> rounds{}; // that gave a point
    int64_t draws = 0;                        // rounds
    std::array<int64_t, kTeamCount> kills{};
    int64_t stuck = 0;      // stuck events of all bots
    int64_t invalid = 0;    // 1: the run stopped at an invalid state
    double tickMsP50 = 0.0; // the time of one Match::tick
    double tickMsP99 = 0.0;
    double tickMsMax = 0.0;
};

struct HeadlessRun {
    bool ok = false;     // false: a match did not start
    std::string message; // empty when ok
    HeadlessReport report;
};

// Runs `options.ticks` ticks of matches with bots only. No ticks in `options` count as 0. The first
// match has `seed`. When a match ends, the next tick is the first one of a new match with the seed
// raised by 1. The run stops at an invalid state.
HeadlessRun runHeadless(const Options &options, std::string_view assetDir, uint64_t seed);

// One `key=value` line for each key of PLAN 11, in the order of PLAN 11. Each line ends with '\n'.
std::string formatReport(const HeadlessReport &report);

// Runs, writes the report to `out` and returns the exit code: 1 for an invalid state, a failed
// start or an `out` that does not take the report. The last two write one [error] log line. A
// failed start writes nothing to `out`.
int headlessMain(const Options &options, std::string_view assetDir, uint64_t seed,
                 std::ostream &out);

// The nearest rank: the value at place ceil(percent * n / 100) of a rising list, counted from 1.
// `percent` is 1 to 100. An empty list gives 0.
int64_t percentile(std::span<const int64_t> sorted, int percent);

} // namespace p341
