#pragma once

#include "render/lighting.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace p341 {

inline constexpr int kDefaultTeamSize = 5;
inline constexpr int kDefaultDifficulty = 3;
inline constexpr int kDefaultRoundsToWin = 7;

inline constexpr int kMaxScreenshotSide = 8192; // pixels

struct ScreenSize {
    int width = 0;
    int height = 0;
    bool operator==(const ScreenSize &) const = default;
};

// The command line of PLAN 11.
struct Options {
    std::string map = "arena01";
    int teamSize = kDefaultTeamSize;
    bool solo = false; // --bots 0
    int difficultyA = kDefaultDifficulty;
    int difficultyB = kDefaultDifficulty;
    int roundsToWin = kDefaultRoundsToWin;
    // The character IDs of a team in slot order. Empty: the auto-draft gives them.
    std::vector<uint8_t> charactersA, charactersB;
    std::optional<uint64_t> seed;   // empty: from the clock when the match starts
    std::optional<int64_t> ticks;   // empty: no limit
    std::optional<Quality> quality; // empty: the setting decides
    // The PNG file for one frame of this size. Both are set or both are empty.
    std::optional<std::string> screenshot;
    std::optional<ScreenSize> size;
    std::optional<std::string> benchmark; // --benchmark FILE: the CSV file of a benchmark run
    bool headless = false;                // needs `ticks`
    bool matchFlag = false;               // a match flag of PLAN 11 was given
    bool showVersion = false;             // --version: print the version and exit
};

struct ParseResult {
    bool ok;
    std::string message; // names the flag that is wrong. Empty when ok
    Options options;
};

// Parses the arguments after the program name. A flag and its value are two arguments, and
// --headless and --version have no value. When a flag is given twice, the last one counts.
ParseResult parseArgs(std::span<const std::string_view> args);

} // namespace p341
