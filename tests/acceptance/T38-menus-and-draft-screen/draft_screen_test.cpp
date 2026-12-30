#include "menus.h"

#include "app/match.h"
#include "bots/gunner.h"
#include "sim/world.h"

#include "acceptance/T23-headless-matches/chain.h"

#include <algorithm>
#include <memory>
#include <random>
#include <set>

using namespace p341;
using namespace menus;

namespace {

constexpr std::uint64_t kSeeds = 20; // plan.md, criterion A2

// The character of each enabled item.
Ids enabledCharacters(const MenuState &state) {
    Ids ids;
    for (const MenuItem &item : menuItems(state)) {
        if (item.id == MenuItemId::Character && item.row.enabled) {
            ids.push_back(static_cast<std::uint8_t>(item.value));
        }
    }
    return ids;
}

// The IDs of a team in a match, one per slot. kNone for an inactive slot.
Ids charactersOf(const Match &match, int team) {
    Ids ids;
    for (int slot = team * kMaxTeamSize; slot < (team + 1) * kMaxTeamSize; ++slot) {
        const PlayerState &player = match.world().state().players[static_cast<std::size_t>(slot)];
        if (player.active) {
            ids.push_back(player.character);
        }
    }
    return ids;
}

} // namespace

// Criteria A2 and R7 (PLAN 15, "Captains"), and the worries "a banned or taken character can still
// be clicked", "the selection stays on a character that was just picked and Enter picks nothing",
// "the bot captain does not act when its team goes first or acts for team A" and "the human picks
// once too often or too rarely at a small team size". `ExpectedDraft` is PLAN 15 without a menu.
TEST_CASE("draft: only free characters are offered and team B acts by itself (5 team sizes and 20 "
          "seeds with random choices of the human)") {
    std::mt19937 random(38);
    std::set<int> firstTeams;
    // "The screens" of plan.md: while turns are left, the list is the roster in its order.
    std::string rosterItems;
    for (std::size_t id = 0; id < characterTable().size(); ++id) {
        rosterItems += "Character " + std::to_string(id) + ", ";
    }
    rosterItems += "Back";
    for (int teamSize = 1; teamSize <= kMaxTeamSize; ++teamSize) {
        for (std::uint64_t seed = 1; seed <= kSeeds; ++seed) {
            CAPTURE(teamSize);
            CAPTURE(seed);
            ExpectedDraft expected(seed, teamSize);
            firstTeams.insert(int{expected.state().turns[0].team});
            MenuState state = startDraft(mainMenu(settingsOf(teamSize)), Hand::Mouse, seed);
            REQUIRE(state.selected == enabledFrom(state, 0));

            const int choices = MatchConfig{}.bansPerTeam + teamSize; // of the human
            for (int choice = 0; choice < choices; ++choice) {
                CAPTURE(choice);
                INFO("menu:     ", text(state.draft), "\nexpected: ", text(expected.state()));
                REQUIRE(state.draft == expected.state());
                REQUIRE(name(state.screen) == "Draft");
                const Ids free = freeCharacters(expected.state());
                REQUIRE(text(enabledCharacters(state)) == text(free));
                // A banned or taken character keeps its row, so no row changes its place.
                REQUIRE(itemNames(state) == rosterItems);

                // The others stay in the list, say who has them and change nothing.
                const std::vector<MenuItem> items = menuItems(state);
                for (int i = 0; i < static_cast<int>(items.size()); ++i) {
                    const MenuItem &item = items[static_cast<std::size_t>(i)];
                    if (item.row.enabled) {
                        continue;
                    }
                    CAPTURE(name(item));
                    CHECK_FALSE(item.row.value.empty());
                    CHECK(step(state, MenuInputKind::Click, i) == state);
                    MenuState forced = state;
                    forced.selected = i;
                    CHECK(step(forced, MenuInputKind::Accept) == forced);
                }

                // By turns with the selected item, with a click and with the keyboard.
                std::uint8_t character = free[random() % free.size()];
                const int before = state.selected;
                int used = before;
                if (choice % 3 == 0 &&
                    items[static_cast<std::size_t>(before)].id == MenuItemId::Character) {
                    character =
                        static_cast<std::uint8_t>(items[static_cast<std::size_t>(before)].value);
                    state = press(state, "Return");
                } else {
                    used = indexOf(state, MenuItemId::Character, int{character});
                    state = choose(state, choice % 3 == 1 ? Hand::Mouse : Hand::Keyboard,
                                   MenuItemId::Character, int{character});
                }
                expected.choose(character);
                if (!isDraftDone(expected.state())) {
                    REQUIRE(state.selected == enabledFrom(state, used));
                }
            }
            INFO("menu:     ", text(state.draft), "\nexpected: ", text(expected.state()));
            REQUIRE(state.draft == expected.state());
            CHECK(isDraftDone(state.draft));
            CHECK(name(state.screen) == "Draft");
            CHECK(isEnabled(state, state.selected));
            CHECK(text(enabledCharacters(state)) == text(picksOf(state.draft, 0, teamSize)));
        }
    }
    CHECK(firstTeams.size() == 2U); // both results of the coin
}

// Criterion R7, second part, and the worries "a second draft repeats the first" and "a team size of
// the menu is lost".
TEST_CASE("draft: a new start gives a new draft of its own seed (table: after Back in the middle "
          "and at the end and after a match and after pause)") {
    constexpr std::uint64_t kSecondSeed = 77;
    constexpr int kTeamSize = 3;
    const MenuState main = mainMenu(settingsOf(kTeamSize));
    const MenuState first = startDraft(main, Hand::Mouse);
    const ExpectedDraft second(kSecondSeed, kTeamSize);
    REQUIRE_FALSE(second.state() == first.draft);

    // Equal inputs give an equal state.
    CHECK(startDraft(main, Hand::Mouse) == first);
    CHECK(play(main, Hand::Mouse) == play(main, Hand::Mouse));

    const MenuState chosen =
        click(first, MenuItemId::Character, int{freeCharacters(first.draft).front()});
    const MenuState playing = play(main, Hand::Mouse);
    struct Row {
        std::string name;
        MenuState state; // `MatchSetup` or `Main`
    };
    const std::vector<Row> rows = {
        {"back in the middle", step(chosen, MenuInputKind::Back)},
        {"back at the end", step(finishDraft(first, Hand::Mouse), MenuInputKind::Back)},
        {"after a match", click(step(playing, MenuInputKind::MatchEnd), MenuItemId::MainMenu)},
        {"after pause", click(pause(playing), MenuItemId::LeaveMatch)},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const MenuState setup =
            row.state.screen == Screen::Main ? click(row.state, MenuItemId::Start) : row.state;
        CHECK(settingsfiles::text(setup.settings) == settingsfiles::text(main.settings));
        const MenuState again = click(setup, MenuItemId::StartDraft, 0, kSecondSeed);
        INFO("menu:     ", text(again.draft), "\nexpected: ", text(second.state()));
        CHECK(again.draft == second.state());

        const MenuState done = finishDraft(again, Hand::Mouse);
        const std::uint8_t last = done.draft.picks[0][kTeamSize - 1];
        const Options options = menuOptions(click(done, MenuItemId::Character, int{last}));
        CHECK(options.seed == kSecondSeed);
        REQUIRE_FALSE(options.charactersA.empty());
        CHECK(int{options.charactersA.front()} == int{last});
    }
}

// Criteria R8 and R5 (PLAN 15, "Captains", decisions 89 and 118), and the worries "the chosen
// character is not in slot 0 or is in the team twice", "the match uses another seed or another
// draft than the screen showed" and "the difficulty reaches one team only".
TEST_CASE("draft result: the match has the characters and the seed and the difficulty of the "
          "screens (5 team sizes and each pick of the human)") {
    for (int teamSize = 1; teamSize <= kMaxTeamSize; ++teamSize) {
        CAPTURE(teamSize);
        Settings settings = settingsOf(teamSize);
        // Never the default.
        settings.difficulty = teamSize == kDefaultDifficulty ? kMaxDifficulty : teamSize;
        const std::uint64_t seed = kSeed + static_cast<std::uint64_t>(teamSize);
        const MenuState done =
            finishDraft(startDraft(mainMenu(settings), Hand::Mouse, seed), Hand::Mouse);
        const Ids teamA = picksOf(done.draft, 0, teamSize);
        const Ids teamB = picksOf(done.draft, 1, teamSize);
        for (const std::uint8_t human : teamA) {
            CAPTURE(int{human});
            const MenuState playing = click(done, MenuItemId::Character, int{human});
            REQUIRE(name(playing.screen) == "Playing");
            CHECK(int{playing.humanCharacter} == int{human});

            Ids slots = {human}; // then the others in pick order
            std::ranges::copy_if(teamA, std::back_inserter(slots),
                                 [human](std::uint8_t id) { return id != human; });
            const Options options = menuOptions(playing);
            CHECK(text(options.charactersA) == text(slots));
            CHECK(text(options.charactersB) == text(teamB));
            CHECK(options.teamSize == teamSize);
            CHECK(options.difficultyA == settings.difficulty);
            CHECK(options.difficultyB == settings.difficulty);
            REQUIRE(options.seed.has_value());
            CHECK(*options.seed == seed);
            CHECK(*options.seed == playing.draft.seed);

            const Options defaults;
            CHECK(options.map == defaults.map);
            CHECK(options.solo == defaults.solo);
            CHECK(options.roundsToWin == defaults.roundsToWin);
            CHECK(options.headless == defaults.headless);
            CHECK(options.matchFlag == defaults.matchFlag);
            CHECK_FALSE(options.ticks.has_value());
            CHECK_FALSE(options.quality.has_value());
            CHECK_FALSE(options.screenshot.has_value());
            CHECK_FALSE(options.size.has_value());

            // A pause and a visit to the settings change nothing of the match.
            const MenuState visited = click(pause(playing), MenuItemId::OpenSettings);
            CHECK(text(menuOptions(visited).charactersA) == text(slots));

            Options onField = options;
            onField.map = "field"; // the small map of T22
            const auto match = std::make_unique<Match>();
            const MatchStart start = match->start(onField, runs::kFieldDir, *options.seed);
            INFO(start.message);
            REQUIRE(start.ok);
            CHECK(text(charactersOf(*match, 0)) == text(slots));
            CHECK(text(charactersOf(*match, 1)) == text(teamB));

            // Slot 0 obeys the human.
            UserCmd cmd{};
            cmd.yaw = 123.0f;
            match->tick(cmd);
            CHECK(match->world().state().players[0].yaw == 123.0f);
        }
    }
}
