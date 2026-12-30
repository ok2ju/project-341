#include "menus.h"

#include "app/match.h"
#include "map/map.h"
#include "sim/world.h"

#include <algorithm>
#include <memory>
#include <set>
#include <span>

using namespace p341;
using namespace menus;

namespace {

// Five code names of the roster separated by commas.
std::string fiveNames() {
    std::string names;
    for (int i = 0; i < kDefaultTeamSize; ++i) {
        names += (i == 0 ? "" : ",") +
                 std::string(characterTable()[static_cast<std::size_t>(i)].codeName);
    }
    return names;
}

} // namespace

// Criterion A4 (PLAN 11, "Command line", decision 144), and the worries "--seed or --rounds alone
// opens the menu" and "--quality or --ticks alone starts a match". Each match flag has the default
// value of its option where one exists: the flag counts and not the value.
TEST_CASE("start: a match flag starts the match and every other command line opens the menu "
          "(table: 19 command lines)") {
    struct Row {
        std::vector<std::string> args;
        Screen screen;
    };
    const std::string teamSize = std::to_string(kDefaultTeamSize);
    const std::string difficulty = std::to_string(kDefaultDifficulty);
    const std::vector<Row> rows = {
        {{"--map", Options{}.map}, Screen::Playing},
        {{"--team-size", teamSize}, Screen::Playing},
        {{"--bots", "0"}, Screen::Playing},
        {{"--skill", difficulty}, Screen::Playing},
        {{"--skill-a", difficulty}, Screen::Playing},
        {{"--skill-b", difficulty}, Screen::Playing},
        {{"--chars-a", fiveNames()}, Screen::Playing},
        {{"--chars-b", fiveNames()}, Screen::Playing},
        {{"--rounds", std::to_string(kDefaultRoundsToWin)}, Screen::Playing},
        {{"--seed", "0"}, Screen::Playing},
        {{"--seed", "1", "--ticks", "1250"}, Screen::Playing},
        {{"--ticks", "1250", "--seed", "1"}, Screen::Playing},
        {{"--quality", "low", "--rounds", "1", "--ticks", "9"}, Screen::Playing},
        {{}, Screen::Main},
        {{"--ticks", "1250"}, Screen::Main},
        {{"--quality", "low"}, Screen::Main},
        {{"--quality", "high", "--ticks", "1250"}, Screen::Main},
        {{"--headless", "--ticks", "1250"}, Screen::Main},
        {{"--screenshot", "a.png", "--size", "1280x720"}, Screen::Main},
    };
    REQUIRE(rows.size() == 19U);
    for (const Row &row : rows) {
        std::string line;
        for (const std::string &arg : row.args) {
            line += arg + " ";
        }
        CAPTURE(line);
        const std::vector<std::string_view> args(row.args.begin(), row.args.end());
        const ParseResult parsed = parseArgs(args);
        INFO(parsed.message);
        REQUIRE(parsed.ok);
        CHECK(parsed.options.matchFlag == (row.screen == Screen::Playing));
        CHECK(name(firstScreen(parsed.options)) == name(row.screen));

        // The state of the start is on that screen, and a match of the command line has a way to
        // the main menu.
        const MenuState state = menuStart(row.screen, Settings{}, settingsfiles::kModes);
        CHECK(name(state.screen) == name(row.screen));
        CHECK(settingsfiles::text(state.settings) == settingsfiles::text(Settings{}));
        if (row.screen == Screen::Playing) {
            CHECK(name(click(pause(state), MenuItemId::LeaveMatch).screen) == "Main");
            const MenuState ended = step(state, MenuInputKind::MatchEnd);
            CHECK(name(click(ended, MenuItemId::MainMenu).screen) == "Main");
        }
    }
}

// Criterion A5: the smoke test of milestone 7 (PLAN 12). It needs no new code of T38.
TEST_CASE("smoke: the auto-draft starts a match on arena01 with the default config (1250 ticks)") {
    constexpr int kTicks = 1250;
    MatchConfig config;
    const DraftState draft =
        autoDraft(kSeed, config.teamSize, config.bansPerTeam, characterTable());
    const auto characters = draftCharacters(draft, kNone);
    std::ranges::copy(characters, config.characters);
    CHECK(std::set<std::uint8_t>(characters.begin(), characters.end()).size() ==
          std::size_t{kMaxPlayers});
    CHECK(std::ranges::count(characters, kNone) == 0);

    const MapResult loaded = loadMap(std::string(P341_ASSET_DIR) + "/maps/arena01.map");
    REQUIRE(loaded.ok);
    World world;
    const LoadResult result = world.load(loaded.map, config, kSeed);
    INFO(result.message);
    REQUIRE(result.ok);

    const auto match = std::make_unique<Match>();
    const MatchStart start = match->start(Options{}, P341_ASSET_DIR, kSeed);
    INFO(start.message);
    REQUIRE(start.ok);
    for (std::size_t slot = 0; slot < characters.size(); ++slot) {
        CAPTURE(slot);
        CHECK(int{match->world().config().characters[slot]} == int{characters[slot]});
        CHECK(int{match->world().state().players[slot].character} == int{characters[slot]});
        CHECK(match->world().state().players[slot].active);
    }
    for (int tick = 1; tick <= kTicks; ++tick) {
        match->tick(UserCmd{});
        CAPTURE(tick);
        REQUIRE(isValid(match->world()));
    }
}
