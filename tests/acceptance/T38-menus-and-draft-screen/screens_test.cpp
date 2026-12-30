#include "menus.h"

#include <algorithm>
#include <map>

using namespace p341;
using namespace menus;

namespace {

constexpr std::array<Hand, 2> kHands{Hand::Keyboard, Hand::Mouse};

// A screen in one situation, and what plan.md says about it in "The screens".
struct ScreenRow {
    std::string name;
    MenuState state;
    std::string items;
    // The items that open another screen. Every other item stays.
    std::map<std::string, Screen> targets;
    Screen back; // the target of the input `Back`
};

std::string characterItems(const Ids &ids) {
    std::string names;
    for (const std::uint8_t id : ids) {
        names += "Character " + std::to_string(int{id}) + ", ";
    }
    return names;
}

std::vector<ScreenRow> screenRows() {
    std::vector<ScreenRow> rows = {
        {"main",
         mainMenu(),
         "Start, OpenSettings, Quit",
         {{"Start", Screen::MatchSetup},
          {"OpenSettings", Screen::Settings},
          {"Quit", Screen::Quit}},
         Screen::Main},
        {"match setup",
         reach(Screen::MatchSetup, Hand::Mouse),
         "TeamSize, Difficulty, StartDraft, Back",
         {{"StartDraft", Screen::Draft}, {"Back", Screen::Main}},
         Screen::Main},
        {"playing", reach(Screen::Playing, Hand::Mouse), "", {}, Screen::Paused},
        {"paused",
         reach(Screen::Paused, Hand::Mouse),
         "Resume, OpenSettings, LeaveMatch",
         {{"Resume", Screen::Playing},
          {"OpenSettings", Screen::Settings},
          {"LeaveMatch", Screen::Main}},
         Screen::Playing},
        {"results",
         reach(Screen::Results, Hand::Mouse),
         "MainMenu",
         {{"MainMenu", Screen::Main}},
         Screen::Main},
        {"settings",
         reach(Screen::Settings, Hand::Mouse),
         "Sensitivity, HorizontalFov, ZoomMode, FrameLimit, Vsync, Fullscreen, Resolution, "
         "Quality, MasterVolume, SpeedMeter, Fps, OpenKeyBindings, Back",
         {{"Sensitivity", Screen::Adjust},
          {"HorizontalFov", Screen::Adjust},
          {"FrameLimit", Screen::Adjust},
          {"Resolution", Screen::Adjust},
          {"MasterVolume", Screen::Adjust},
          {"OpenKeyBindings", Screen::KeyBindings},
          {"Back", Screen::Main}},
         Screen::Main},
        {"key capture",
         reach(Screen::KeyCapture, Hand::Mouse),
         "Cancel",
         {{"Cancel", Screen::KeyBindings}},
         Screen::KeyBindings},
        {"quit", reach(Screen::Quit, Hand::Mouse), "", {}, Screen::Quit},
    };

    for (const MenuItemId id :
         {MenuItemId::Sensitivity, MenuItemId::HorizontalFov, MenuItemId::FrameLimit,
          MenuItemId::Resolution, MenuItemId::MasterVolume}) {
        const std::string noLimit = id == MenuItemId::FrameLimit ? "NoLimit, " : "";
        rows.push_back({"adjust " + name(id),
                        click(reach(Screen::Settings, Hand::Mouse), id),
                        "BigStepUp, StepUp, StepDown, BigStepDown, " + noLimit + "Back",
                        {{"Back", Screen::Settings}},
                        Screen::Settings});
    }

    ScreenRow keys{"key bindings",
                   reach(Screen::KeyBindings, Hand::Mouse),
                   "",
                   {{"Back", Screen::Settings}},
                   Screen::Settings};
    for (int action = 0; action < kActionCount; ++action) {
        const std::string item = "Key " + std::to_string(action);
        keys.items += item + ", ";
        keys.targets[item] = Screen::KeyCapture;
    }
    keys.items += "DefaultKeys, Back";
    rows.push_back(keys);

    Ids roster;
    for (std::size_t id = 0; id < characterTable().size(); ++id) {
        roster.push_back(static_cast<std::uint8_t>(id));
    }
    const MenuState draft = reach(Screen::Draft, Hand::Mouse);
    rows.push_back({"draft with turns left",
                    draft,
                    characterItems(roster) + "Back",
                    {{"Back", Screen::MatchSetup}},
                    Screen::MatchSetup});

    const MenuState done = finishDraft(draft, Hand::Mouse);
    const Ids picks = picksOf(done.draft, 0, kMaxTeamSize);
    ScreenRow finished{"finished draft",
                       done,
                       characterItems(picks) + "Back",
                       {{"Back", Screen::MatchSetup}},
                       Screen::MatchSetup};
    for (const std::uint8_t id : picks) {
        finished.targets["Character " + std::to_string(int{id})] = Screen::Playing;
    }
    rows.push_back(finished);
    return rows;
}

} // namespace

// Criterion A1 (PLAN 10, "Menus"), and the worries "a screen has no way out with the mouse only"
// and "with the keyboard only". The keyboard run presses `Up`, `Down`, `Return`, `Escape` and the
// pause key. The mouse run presses `Left mouse` over an item, and `Mouse 4` for pause.
TEST_CASE("screens: each one is reached and left with the keyboard only and with the mouse only "
          "(table: 11 screens and 2 hands)") {
    struct Row {
        Screen screen;
        std::optional<MenuItemId> item;  // a way out. Empty: the pause input
        std::optional<Screen> escapesTo; // the way out with Escape in a menu
        Screen target;                   // of the item
    };
    const std::vector<Row> rows = {
        {Screen::Main, MenuItemId::Start, {}, Screen::MatchSetup},
        {Screen::MatchSetup, MenuItemId::Back, Screen::Main, Screen::Main},
        {Screen::Draft, MenuItemId::Back, Screen::MatchSetup, Screen::MatchSetup},
        {Screen::Playing, {}, {}, Screen::Paused},
        {Screen::Paused, MenuItemId::Resume, Screen::Playing, Screen::Playing},
        {Screen::Results, MenuItemId::MainMenu, Screen::Main, Screen::Main},
        {Screen::Settings, MenuItemId::Back, Screen::Main, Screen::Main},
        {Screen::Adjust, MenuItemId::Back, Screen::Settings, Screen::Settings},
        {Screen::KeyBindings, MenuItemId::Back, Screen::Settings, Screen::Settings},
        {Screen::KeyCapture, MenuItemId::Cancel, Screen::KeyBindings, Screen::KeyBindings},
    };
    REQUIRE(rows.size() + 1 == kScreens.size()); // `Quit` is the end of the program
    for (const Hand hand : kHands) {
        INFO("with the ", name(hand));
        CHECK(name(reach(Screen::Quit, hand).screen) == "Quit");
        for (const Row &row : rows) {
            CAPTURE(name(row.screen));
            const MenuState state = reach(row.screen, hand);
            REQUIRE(name(state.screen) == name(row.screen));
            if (!row.item) {
                // The mouse run has the pause button only after `reach` of the pause screen.
                const MenuState playing =
                    hand == Hand::Keyboard
                        ? state
                        : choose(reach(Screen::Paused, hand), hand, MenuItemId::Resume);
                REQUIRE(name(playing.screen) == "Playing");
                CHECK(name(pause(playing).screen) == name(row.target));
                continue;
            }
            // On the key screen `Return` is a key to bind, so the keyboard leaves with Escape.
            if (hand == Hand::Mouse || row.screen != Screen::KeyCapture) {
                CHECK(name(choose(state, hand, *row.item).screen) == name(row.target));
            }
            if (hand == Hand::Keyboard && row.escapesTo) {
                CHECK(name(press(state, "Escape").screen) == name(*row.escapesTo));
            }
        }
    }

    // `Up` is the short way to the last item.
    MenuState state = press(mainMenu(), "Up");
    CHECK(selectedName(state) == "Quit");
    state = press(press(state, "Up"), "Keypad Enter");
    CHECK(name(state.screen) == "Settings");
}

// Criterion R1 (PLAN 10, decision 144), and the worries "Esc in the main menu quits the game" and
// "the match end leaves the player with no way to the menu".
TEST_CASE("screens: the items stand in their order and each item and Back lead to their screen "
          "(table: 16 situations)") {
    const std::vector<ScreenRow> rows = screenRows();
    REQUIRE(rows.size() == 16U);
    for (const ScreenRow &row : rows) {
        CAPTURE(row.name);
        CHECK(itemNames(row.state) == row.items);

        const std::vector<MenuItem> items = menuItems(row.state);
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (!items[i].row.enabled) {
                continue;
            }
            const std::string item = name(items[i]);
            CAPTURE(item);
            const auto target = row.targets.find(item);
            const Screen expected = target != row.targets.end() ? target->second : row.state.screen;
            const MenuState clicked =
                step(row.state, MenuInputKind::Click, static_cast<int>(i), "", kSeed);
            CHECK(name(clicked.screen) == name(expected));
            // `Accept` on the selected item does the same as a click on it.
            MenuState selected = row.state;
            selected.selected = static_cast<int>(i);
            CHECK(step(selected, MenuInputKind::Accept, -1, "", kSeed) == clicked);
            // A new screen has its first enabled item selected. The way back is in the next test.
            const bool isReturn = item == "Back" || item == "Cancel";
            const bool isMenu = expected != Screen::Playing && expected != Screen::Quit;
            if (expected != row.state.screen && isMenu && !isReturn) {
                CHECK(clicked.selected == enabledFrom(clicked, 0));
            }
            // The items `Back` and `Cancel` act as the input `Back`.
            if (isReturn) {
                CHECK(clicked == step(row.state, MenuInputKind::Back, -1, "", kSeed));
            }
        }

        const MenuState back = step(row.state, MenuInputKind::Back);
        CHECK(name(back.screen) == name(row.back));
        if (row.back == row.state.screen) {
            CHECK(back == row.state);
        }

        // `Back` and the end of the match open a new screen too: its first enabled item is
        // selected, whatever was selected before. A match has no item, so its index is free. The
        // screens that return to their opening item are in the next test.
        const Screen screen = row.state.screen;
        const bool isOpened = screen == Screen::Settings || screen == Screen::Adjust ||
                              screen == Screen::KeyBindings || screen == Screen::KeyCapture;
        const int last = items.empty() ? 2 : static_cast<int>(items.size()) - 1;
        for (int index = 0; index <= last; ++index) {
            CAPTURE(index);
            MenuState from = row.state;
            from.selected = index;
            std::vector<MenuState> opened;
            if (row.back != screen && !isOpened) {
                opened.push_back(step(from, MenuInputKind::Back));
            }
            if (screen == Screen::Playing) {
                opened.push_back(step(from, MenuInputKind::MatchEnd));
                CHECK(name(opened.back().screen) == "Results");
            }
            for (const MenuState &next : opened) {
                CAPTURE(name(next.screen));
                if (!menuItems(next).empty()) {
                    CHECK(next.selected == enabledFrom(next, 0));
                }
            }
        }
    }
}

// Criterion R2 (PLAN 10, "Menus"), and the worry "settings opened from pause return to the main
// menu and lose the match".
TEST_CASE("settings: they return to the screen that opened them and select the item that opened "
          "each screen (table: from the main menu and from pause)") {
    constexpr int kJump = static_cast<int>(Action::Jump);
    for (const Screen opener : {Screen::Main, Screen::Paused}) {
        CAPTURE(name(opener));
        const MenuState start = reach(opener, Hand::Keyboard);
        MenuState state = click(start, MenuItemId::OpenSettings);
        REQUIRE(name(state.screen) == "Settings");

        state = click(state, MenuItemId::FrameLimit);
        state = click(state, MenuItemId::StepUp);
        state = step(state, MenuInputKind::Back);
        CHECK(name(state.screen) == "Settings");
        CHECK(selectedName(state) == "FrameLimit");

        state = click(state, MenuItemId::OpenKeyBindings);
        const MenuState capture = click(state, MenuItemId::Key, kJump);
        for (const MenuState &left :
             {step(capture, MenuInputKind::Back), click(capture, MenuItemId::Cancel),
              step(capture, MenuInputKind::Key, -1, "H")}) {
            CHECK(name(left.screen) == "KeyBindings");
            CHECK(selectedName(left) == "Key " + std::to_string(kJump));
        }
        state = step(step(capture, MenuInputKind::Key, -1, "H"), MenuInputKind::Back);
        CHECK(name(state.screen) == "Settings");
        CHECK(selectedName(state) == "OpenKeyBindings");

        // The mouse leaves with the item `Back`, and it goes to the same screen as the input.
        CHECK(click(state, MenuItemId::Back) == step(state, MenuInputKind::Back));
        state = step(state, MenuInputKind::Back);
        CHECK(name(state.screen) == name(opener));
        CHECK(selectedName(state) == "OpenSettings");
        CHECK(state.settings.frameLimit == kDefaultFrameLimit + 10); // the small step of plan.md
        CHECK(settingsfiles::inputOf(state.settings.keys, Action::Jump) == "H");

        // The match is still the one of the draft, and it goes on.
        CHECK(state.draft == start.draft);
        CHECK(int{state.humanCharacter} == int{start.humanCharacter});
        if (opener == Screen::Paused) {
            CHECK(name(click(state, MenuItemId::Resume).screen) == "Playing");
        }
    }
}

// Criterion R3 ("Exact rules" of plan.md). The disabled items are those of a draft.
TEST_CASE("selection: Up and Down visit each enabled item and wrap and skip the others (table: 16 "
          "situations)") {
    int withDisabled = 0; // the situations with an item to skip
    for (const ScreenRow &row : screenRows()) {
        CAPTURE(row.name);
        std::vector<int> enabled;
        for (int i = 0; i < static_cast<int>(menuItems(row.state).size()); ++i) {
            if (isEnabled(row.state, i)) {
                enabled.push_back(i);
            }
        }
        if (enabled.empty()) {
            continue; // `Playing` and `Quit`
        }
        withDisabled += enabled.size() < menuItems(row.state).size() ? 1 : 0;
        MenuState down = row.state;
        down.selected = enabled.front();
        MenuState up = down;
        for (std::size_t i = 1; i <= enabled.size(); ++i) {
            down = step(down, MenuInputKind::Down);
            up = step(up, MenuInputKind::Up);
            CHECK(down.selected == enabled[i % enabled.size()]);
            CHECK(up.selected == enabled[(enabled.size() - i) % enabled.size()]);
            CHECK(name(down.screen) == name(row.state.screen));
            CHECK(settingsfiles::text(down.settings) == settingsfiles::text(row.state.settings));
            CHECK(down.draft == row.state.draft);
        }
    }
    // Without a disabled item in the table no step above shows a skip.
    CHECK(withDisabled > 0);
}

// Criterion R3, second part.
TEST_CASE("selection: an input that the screen does not take changes nothing (table: 16 "
          "situations and each kind of input)") {
    int disabledClicks = 0;
    for (const ScreenRow &row : screenRows()) {
        CAPTURE(row.name);
        const MenuState &state = row.state;
        const int count = static_cast<int>(menuItems(state).size());
        CHECK(step(state, MenuInputKind::Click, -1) == state);
        CHECK(step(state, MenuInputKind::Click, count) == state);
        CHECK(step(state, MenuInputKind::Click, count + 7) == state);
        for (int i = 0; i < count; ++i) {
            if (!isEnabled(state, i)) {
                CHECK(step(state, MenuInputKind::Click, i) == state);
                ++disabledClicks;
            }
        }
        if (state.screen != Screen::KeyCapture) {
            CHECK(step(state, MenuInputKind::Key, -1, "H") == state);
        }
        if (state.screen != Screen::Playing) {
            CHECK(step(state, MenuInputKind::MatchEnd) == state);
        }
        if (count == 0) { // `Playing` and `Quit`
            CHECK(step(state, MenuInputKind::Up) == state);
            CHECK(step(state, MenuInputKind::Down) == state);
            CHECK(step(state, MenuInputKind::Accept) == state);
            CHECK(step(state, MenuInputKind::Click, 0) == state);
        }
    }
    // Without a disabled item in the table no click above is on one.
    CHECK(disabledClicks > 0);
}

// Criteria R9 and A1, "menuInputFor" of plan.md (decision 585), and the worries "pause on another
// key or on a mouse button does not pause" and "Esc on the key screen binds Escape".
TEST_CASE("inputs: the pause input pauses a match and the keys of a menu are fixed (table: 5 pause "
          "inputs)") {
    for (const std::string input : {"Escape", "P", "Mouse 4", "Middle mouse", "Return"}) {
        CAPTURE(input);
        Settings settings;
        REQUIRE(bindAction(settings.keys, Action::Pause, input));

        const MenuState playing = reach(Screen::Playing, Hand::Mouse, settings);
        CHECK(name(press(playing, input).screen) == "Paused");
        for (const std::string other : {"Escape", "P", "Mouse 4", "Middle mouse", "Return", "Up",
                                        "Down", "Left mouse", "W", "Keypad Enter"}) {
            CAPTURE(other);
            CHECK(menuInputFor(playing, other, -1).has_value() == (other == input));
        }

        for (const Screen screen : kScreens) {
            if (screen == Screen::Playing || screen == Screen::KeyCapture ||
                screen == Screen::Quit) {
                continue;
            }
            CAPTURE(name(screen));
            // Keyboard: `reach` with the mouse would bind pause to `Mouse 4`.
            const MenuState state =
                screen == Screen::Paused ? pause(playing) : reach(screen, Hand::Keyboard, settings);
            const auto kindOf = [&state](const std::string &pressed, int item) {
                const std::optional<MenuInput> made = menuInputFor(state, pressed, item);
                return made ? static_cast<int>(made->kind) : -1;
            };
            CHECK(kindOf("Up", -1) == static_cast<int>(MenuInputKind::Up));
            CHECK(kindOf("Down", -1) == static_cast<int>(MenuInputKind::Down));
            CHECK(kindOf("Return", -1) == static_cast<int>(MenuInputKind::Accept));
            CHECK(kindOf("Keypad Enter", -1) == static_cast<int>(MenuInputKind::Accept));
            CHECK(kindOf("Escape", -1) == static_cast<int>(MenuInputKind::Back));
            CHECK(kindOf("Left mouse", 0) == static_cast<int>(MenuInputKind::Click));
            CHECK(menuInputFor(state, "Left mouse", 0)->item == 0);
            CHECK(kindOf("Left mouse", -1) == -1);
            for (const std::string other : {"P", "Mouse 4", "Middle mouse", "Right mouse", "W"}) {
                CAPTURE(other);
                CHECK(kindOf(other, 0) == -1);
            }
        }

        const MenuState capture = reach(Screen::KeyCapture, Hand::Keyboard, settings);
        CHECK(menuInputFor(capture, "Escape", -1)->kind == MenuInputKind::Back);
        CHECK(menuInputFor(capture, "Left mouse", 0)->kind == MenuInputKind::Click);
        for (const std::string other : {"Up", "Down", "Return", "Mouse 4", "Left mouse", "H"}) {
            CAPTURE(other);
            const std::optional<MenuInput> made = menuInputFor(capture, other, -1);
            REQUIRE(made.has_value());
            CHECK(made->kind == MenuInputKind::Key);
            CHECK(made->key == other);
        }
    }
}
