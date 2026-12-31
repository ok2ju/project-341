#include "app/options.h"

#include "sim/character.h"
#include "sim/limits.h"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <iterator>
#include <limits>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace p341 {

namespace {

constexpr int kMinDifficulty = 1;
constexpr int kMaxDifficulty = 5;

// The two flags with no value.
constexpr std::string_view kHeadlessFlag = "--headless";
constexpr std::string_view kVersionFlag = "--version";

// The flags read so far. The difficulty of one team wins over --skill in any order, so the three
// values stay apart until the end.
struct Parsed {
    Options options;
    std::optional<int> difficulty;
    std::optional<int> difficultyA;
    std::optional<int> difficultyB;
};

// Reads the whole of `text` as a decimal number from `min` to `max`.
template <typename T> std::optional<T> parseNumber(std::string_view text, T min, T max) {
    T value = 0;
    const std::from_chars_result result =
        std::from_chars(text.data(), text.data() + text.size(), value);
    const bool readsAll = result.ptr == text.data() + text.size();
    if (result.ec != std::errc() || !readsAll || value < min || value > max) {
        return std::nullopt;
    }
    return value;
}

// Writes the number to `target`. Returns false, and leaves `target` alone, on a bad value.
template <typename T, typename Target>
bool readNumber(std::string_view text, T min, T max, Target &target) {
    const std::optional<T> value = parseNumber<T>(text, min, max);
    if (value) {
        target = *value;
    }
    return value.has_value();
}

// A value that starts with "--" is the next flag: the name was forgotten.
bool isName(std::string_view value) { return !value.empty() && !value.starts_with("--"); }

// Reads "<width>x<height>".
std::optional<ScreenSize> parseSize(std::string_view text) {
    const std::size_t split = text.find('x');
    if (split == std::string_view::npos) {
        return std::nullopt;
    }
    const std::optional<int> width = parseNumber(text.substr(0, split), 1, kMaxScreenshotSide);
    const std::optional<int> height = parseNumber(text.substr(split + 1), 1, kMaxScreenshotSide);
    if (!width || !height) {
        return std::nullopt;
    }
    return ScreenSize{.width = *width, .height = *height};
}

// Reads code names separated by commas into their character IDs. Returns false on a name that is
// not in the roster, and an empty name never is.
bool readCharacters(std::string_view text, std::vector<uint8_t> &target) {
    const std::span<const CharacterRow> roster = characterTable();
    target.clear();
    while (true) {
        const std::size_t comma = text.find(',');
        const auto row = std::ranges::find(roster, text.substr(0, comma), &CharacterRow::codeName);
        if (row == roster.end()) {
            return false;
        }
        target.push_back(static_cast<uint8_t>(row - roster.begin()));
        if (comma == std::string_view::npos) {
            return true;
        }
        text.remove_prefix(comma + 1);
    }
}

// Returns why the lists of characters do not fit the teams, or an empty text.
std::string charactersError(const Options &options) {
    if (options.solo && !options.charactersB.empty()) {
        return "--chars-b does not go with --bots 0, which has no team B";
    }
    const std::size_t teamSize = options.solo ? 1 : static_cast<std::size_t>(options.teamSize);
    for (const auto &[flag, characters] : {
             std::pair("--chars-a", &options.charactersA),
             std::pair("--chars-b", &options.charactersB),
         }) {
        if (!characters->empty() && characters->size() != teamSize) {
            return std::string(flag) + " needs one name for each player of the team, " +
                   std::to_string(teamSize) + ", not " + std::to_string(characters->size());
        }
    }
    return {};
}

// Returns why the flags do not go together, or an empty text.
std::string combinationError(const Options &options) {
    if (options.benchmark) {
        const std::string name = "--benchmark";
        if (options.headless) {
            return name + " draws in the window, so it does not go with --headless";
        }
        if (options.screenshot || options.size) {
            return name + " draws in the window, so it does not go with --screenshot or --size";
        }
        if (options.solo) {
            return name + " runs bots only, so it does not go with --bots 0";
        }
    }

    if (options.headless) {
        const std::string name(kHeadlessFlag);
        if (!options.ticks) {
            return name + " needs the flag --ticks";
        }
        if (options.solo) {
            return name + " runs bots only, so it does not go with --bots 0";
        }
        if (options.screenshot || options.size) {
            return name + " draws nothing, so it does not go with --screenshot or --size";
        }
    }

    if (options.screenshot.has_value() != options.size.has_value()) {
        return options.size ? "--size needs the flag --screenshot"
                            : "--screenshot needs the flag --size";
    }
    return {};
}

struct Flag {
    std::string_view name;
    bool isMatchFlag = false;  // PLAN 11: it starts straight into the match
    std::string_view expected; // completes the error message "<name> needs ..."
    bool (*read)(std::string_view value, Parsed &parsed); // false: a bad value
};

constexpr Flag kFlags[] = {
    {
        .name = "--map",
        .isMatchFlag = true,
        .expected = "a map name",
        .read =
            [](std::string_view value, Parsed &parsed) {
                parsed.options.map = value;
                return isName(value);
            },
    },
    {
        .name = "--team-size",
        .isMatchFlag = true,
        .expected = "a number from 1 to 5",
        .read =
            [](std::string_view value, Parsed &parsed) {
                return readNumber(value, 1, kMaxTeamSize, parsed.options.teamSize);
            },
    },
    {
        .name = "--bots",
        .isMatchFlag = true,
        .expected = "the value 0",
        .read =
            [](std::string_view value, Parsed &parsed) {
                parsed.options.solo = parseNumber(value, 0, 0).has_value();
                return parsed.options.solo;
            },
    },
    {
        .name = "--skill",
        .isMatchFlag = true,
        .expected = "a number from 1 to 5",
        .read =
            [](std::string_view value, Parsed &parsed) {
                return readNumber(value, kMinDifficulty, kMaxDifficulty, parsed.difficulty);
            },
    },
    {
        .name = "--skill-a",
        .isMatchFlag = true,
        .expected = "a number from 1 to 5",
        .read =
            [](std::string_view value, Parsed &parsed) {
                return readNumber(value, kMinDifficulty, kMaxDifficulty, parsed.difficultyA);
            },
    },
    {
        .name = "--skill-b",
        .isMatchFlag = true,
        .expected = "a number from 1 to 5",
        .read =
            [](std::string_view value, Parsed &parsed) {
                return readNumber(value, kMinDifficulty, kMaxDifficulty, parsed.difficultyB);
            },
    },
    {
        .name = "--chars-a",
        .isMatchFlag = true,
        .expected = "code names of characters separated by commas",
        .read = [](std::string_view value,
                   Parsed &parsed) { return readCharacters(value, parsed.options.charactersA); },
    },
    {
        .name = "--chars-b",
        .isMatchFlag = true,
        .expected = "code names of characters separated by commas",
        .read = [](std::string_view value,
                   Parsed &parsed) { return readCharacters(value, parsed.options.charactersB); },
    },
    {
        .name = "--rounds",
        .isMatchFlag = true,
        .expected = "a number of 1 or more",
        .read =
            [](std::string_view value, Parsed &parsed) {
                return readNumber(value, 1, std::numeric_limits<int>::max(),
                                  parsed.options.roundsToWin);
            },
    },
    {
        .name = "--seed",
        .isMatchFlag = true,
        .expected = "a number from 0 to 18446744073709551615",
        .read =
            [](std::string_view value, Parsed &parsed) {
                return readNumber<uint64_t>(value, 0, std::numeric_limits<uint64_t>::max(),
                                            parsed.options.seed);
            },
    },
    {
        .name = "--ticks",
        .expected = "a number of 0 or more",
        .read =
            [](std::string_view value, Parsed &parsed) {
                return readNumber<int64_t>(value, 0, std::numeric_limits<int64_t>::max(),
                                           parsed.options.ticks);
            },
    },
    {
        .name = "--quality",
        .expected = "the value low or high",
        .read =
            [](std::string_view value, Parsed &parsed) {
                parsed.options.quality = value == "low" ? Quality::Low : Quality::High;
                return value == "low" || value == "high";
            },
    },
    {
        .name = "--screenshot",
        .expected = "a file name",
        .read =
            [](std::string_view value, Parsed &parsed) {
                parsed.options.screenshot = value;
                return isName(value);
            },
    },
    {
        .name = "--size",
        .expected = "a width and a height from 1 to 8192, as in 1920x1080",
        .read =
            [](std::string_view value, Parsed &parsed) {
                parsed.options.size = parseSize(value);
                return parsed.options.size.has_value();
            },
    },
    {
        .name = "--benchmark",
        .expected = "a file name",
        .read =
            [](std::string_view value, Parsed &parsed) {
                parsed.options.benchmark = value;
                return isName(value);
            },
    },
};

ParseResult parseError(std::string message) {
    return {.ok = false, .message = std::move(message), .options = {}};
}

} // namespace

ParseResult parseArgs(std::span<const std::string_view> args) {
    Parsed parsed;
    std::size_t index = 0;
    while (index < args.size()) {
        const std::string name(args[index++]);
        if (name == kHeadlessFlag) {
            parsed.options.headless = true;
            continue;
        }
        if (name == kVersionFlag) {
            parsed.options.showVersion = true;
            continue;
        }
        const auto *const flag = std::ranges::find(kFlags, name, &Flag::name);
        if (flag == std::end(kFlags)) {
            return parseError("unknown flag " + name);
        }
        const std::string needs = name + " needs " + std::string(flag->expected);
        if (index == args.size()) {
            return parseError(needs + ", but has no value");
        }
        const std::string_view value = args[index++];
        if (!flag->read(value, parsed)) {
            return parseError(needs + ", not \"" + std::string(value) + "\"");
        }
        parsed.options.matchFlag = parsed.options.matchFlag || flag->isMatchFlag;
    }

    if (std::string error = combinationError(parsed.options); !error.empty()) {
        return parseError(std::move(error));
    }
    if (std::string error = charactersError(parsed.options); !error.empty()) {
        return parseError(std::move(error));
    }

    Options options = std::move(parsed.options);
    const int both = parsed.difficulty.value_or(kDefaultDifficulty);
    options.difficultyA = parsed.difficultyA.value_or(both);
    options.difficultyB = parsed.difficultyB.value_or(both);
    return {.ok = true, .message = "", .options = std::move(options)};
}

} // namespace p341
