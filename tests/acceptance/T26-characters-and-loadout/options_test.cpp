#include <doctest/doctest.h>

#include "app/options.h"

#include "loadout.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;
using loadout::idOf;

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

// The code names of a list: "Bolt Mast", or "" for an empty list.
std::string namesOf(const std::vector<std::uint8_t> &characters) {
    std::string line;
    for (const std::uint8_t id : characters) {
        line += line.empty() ? "" : " ";
        line += id < characterTable().size() ? std::string(characterTable()[id].codeName) : "?";
    }
    return line;
}

} // namespace

// Criteria A4 and R11 (PLAN 11), and the worries "duplicates are refused" and "--chars-b goes to
// team A". The IDs come in slot order.
TEST_CASE("flags: --chars-a and --chars-b give the characters of each team in slot order (table: "
          "13 lines)") {
    struct Row {
        const char *line;
        const char *teamA;
        const char *teamB;
    };
    const std::vector<Row> rows = {
        {"", "", ""},
        {"--team-size 2", "", ""},
        {"--team-size 2 --chars-a Bolt,Mast --chars-b Mast,Mast", "Bolt Mast", "Mast Mast"},
        {"--chars-b Mast,Mast --chars-a Bolt,Mast --team-size 2", "Bolt Mast", "Mast Mast"},
        {"--team-size 2 --chars-a Mast,Bolt", "Mast Bolt", ""},
        {"--chars-a Mast,Bolt --team-size 2", "Mast Bolt", ""},
        {"--team-size 1 --chars-b Mast", "", "Mast"},
        {"--chars-b Mast --team-size 1", "", "Mast"},
        {"--chars-a Bolt,Bolt,Bolt,Bolt,Bolt", "Bolt Bolt Bolt Bolt Bolt", ""},
        {"--bots 0 --chars-a Mast", "Mast", ""},
        {"--chars-a Mast --bots 0", "Mast", ""},
        {"--bots 0 --team-size 3 --chars-a Bolt", "Bolt", ""},
        // options.h: when a flag is given twice, the last one counts.
        {"--team-size 1 --chars-a Bolt --chars-a Mast", "Mast", ""},
    };
    for (const Row &row : rows) {
        CAPTURE(row.line);
        const ParseResult result = parse(row.line);
        CAPTURE(result.message);
        CHECK(result.ok);
        CHECK(result.message == "");
        CHECK(namesOf(result.options.charactersA) == row.teamA);
        CHECK(namesOf(result.options.charactersB) == row.teamB);
    }
}

// Criteria A4 and R11, and the worries "an unknown name gives an auto-draft in place of an error",
// "a wrong count of names passes when --team-size comes after the list" and "a trailing comma
// passes". In most rows with an empty name the count is right when the empty name counts, or when
// it does not.
TEST_CASE("flags: a wrong list of characters is an error that names the flag (table: 26 lines)") {
    struct Row {
        const char *line;
        const char *flag;
    };
    const std::vector<Row> rows = {
        {"--team-size 1 --chars-a Nobody", "--chars-a"},
        {"--team-size 1 --chars-b Nobody", "--chars-b"},
        {"--team-size 2 --chars-a Bolt,Nobody", "--chars-a"},
        {"--team-size 1 --chars-a bolt", "--chars-a"},
        {"--team-size 1 --chars-a BOLT", "--chars-a"},
        {"--team-size 1 --chars-a Bol", "--chars-a"},
        {"--team-size 1 --chars-a Bolts", "--chars-a"},
        {"--team-size 2 --chars-a Bolt", "--chars-a"},
        {"--chars-a Bolt --team-size 2", "--chars-a"},
        {"--team-size 1 --chars-a Bolt,Mast", "--chars-a"},
        {"--chars-a Bolt,Mast --team-size 1", "--chars-a"},
        {"--chars-a Bolt", "--chars-a"},
        {"--team-size 2 --chars-b Bolt", "--chars-b"},
        {"--chars-b Bolt --team-size 2", "--chars-b"},
        {"--chars-b Bolt,Mast --team-size 1", "--chars-b"},
        {"--team-size 1 --chars-a Bolt,", "--chars-a"},
        {"--team-size 2 --chars-a Bolt,", "--chars-a"},
        {"--team-size 2 --chars-b ,Bolt", "--chars-b"},
        {"--team-size 2 --chars-a Bolt,,Mast", "--chars-a"},
        {"--team-size 1 --chars-a ,", "--chars-a"},
        {"--chars-a", "--chars-a"},
        {"--team-size 1 --chars-b", "--chars-b"},
        {"--bots 0 --chars-b Bolt", "--chars-b"},
        {"--chars-b Bolt --bots 0", "--chars-b"},
        {"--bots 0 --chars-a Bolt,Mast", "--chars-a"},
        {"--bots 0 --team-size 2 --chars-a Bolt,Mast", "--chars-a"},
    };
    for (const Row &row : rows) {
        CAPTURE(row.line);
        const ParseResult result = parse(row.line);
        CHECK_FALSE(result.ok);
        CAPTURE(result.message);
        CHECK(result.message.find(row.flag) != std::string::npos);
    }

    // An empty value, as `--chars-a ""` gives it.
    const std::vector<std::string_view> args = {"--team-size", "1", "--chars-a", ""};
    const ParseResult empty = parseArgs(args);
    CHECK_FALSE(empty.ok);
    CHECK(empty.message.find("--chars-a") != std::string::npos);
}
