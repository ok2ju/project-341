#include "menus.h"

#include "audio/sounds.h"
#include "bots/gunner.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <random>
#include <set>

using namespace p341;
using namespace menus;
using settingsfiles::inputOf;

namespace {

// Settings with no default value, so a step that resets another setting shows. Each number is a
// multiple of the small step of its setting.
Settings ownSettings() {
    Settings settings;
    settings.sensitivity = 7.3f;
    settings.horizontalFov = 112.0f;
    settings.zoomMode = ZoomMode::Toggle;
    settings.frameLimit = 140;
    settings.vsync = true;
    settings.fullscreen = false;
    settings.resolution = settingsfiles::kModes[1];
    settings.quality = Quality::Low;
    settings.masterVolume = 35;
    settings.speedMeter = true;
    settings.fps = true;
    settings.teamSize = 2;
    settings.difficulty = 4;
    REQUIRE(bindAction(settings.keys, Action::Jump, "J"));
    REQUIRE(bindAction(settings.keys, Action::Pause, "Mouse 5"));
    return settings;
}

// The screen `Adjust` of one setting.
MenuState adjust(MenuItemId id, const Settings &settings = {}) {
    return click(reach(Screen::Settings, Hand::Mouse, settings), id);
}

// The four steps of `Adjust`.
struct StepRow {
    MenuItemId id;
    bool isBig;
    int sign;
};
constexpr std::array<StepRow, 4> kSteps{{
    {MenuItemId::BigStepUp, true, 1},
    {MenuItemId::StepUp, false, 1},
    {MenuItemId::StepDown, false, -1},
    {MenuItemId::BigStepDown, true, -1},
}};

// A number of the settings, counted in its small steps, so that the expected value has no rounding
// error of its own.
struct NumberRow {
    MenuItemId id;
    int min; // in small steps
    int max;
    int start; // the default
    int big;
    std::function<void(Settings &, int)> set; // to a number of small steps
};

std::vector<NumberRow> numberRows() {
    const auto tenths = [](double value) { return static_cast<int>(value * 10.0 + 0.5); };
    return {
        {MenuItemId::Sensitivity, tenths(kMinSensitivity), tenths(kMaxSensitivity),
         tenths(static_cast<double>(kDefaultSensitivity)), 10,
         [](Settings &s, int steps) { s.sensitivity = static_cast<float>(steps) / 10.0f; }},
        {MenuItemId::HorizontalFov, static_cast<int>(kMinHorizontalFov),
         static_cast<int>(kMaxHorizontalFov), static_cast<int>(kDefaultHorizontalFov), 10,
         [](Settings &s, int steps) { s.horizontalFov = static_cast<float>(steps); }},
        {MenuItemId::FrameLimit, kMinFrameLimit / 10, kMaxFrameLimit / 10, kDefaultFrameLimit / 10,
         10, [](Settings &s, int steps) { s.frameLimit = steps * 10; }},
        {MenuItemId::MasterVolume, 0, kMaxMasterVolume, kDefaultMasterVolume, 10,
         [](Settings &s, int steps) { s.masterVolume = steps; }},
    };
}

int differentInputs(const KeyBindings &keys) {
    return static_cast<int>(std::set<std::string>(keys.inputs.begin(), keys.inputs.end()).size());
}

} // namespace

// Criterion A3 (PLAN 10, "Settings"), and the worries "one setting of the screen changes another
// one", "a changed setting is not in the file after a restart" and "a team size of the menu is
// lost". The whole of `Settings` is compared after each change.
TEST_CASE("settings: a change through the menu is in a fresh load of the file and changes nothing "
          "else (table: 13 settings and a key from the defaults and from other values)") {
    struct Row {
        MenuItemId item;
        MenuItemId change; // on the screen `Adjust`. `Back`: the item itself changes the value
        std::function<void(Settings &)> fromDefaults;
        std::function<void(Settings &)> fromOwn;
    };
    const MenuItemId self = MenuItemId::Back;
    // From the defaults, a number is its default constant and one step of plan.md: 0.1 for the
    // sensitivity, 10 for the field of view, 100 for the frame limit and 1 for the volume.
    const std::vector<Row> rows = {
        {MenuItemId::Sensitivity, MenuItemId::StepUp,
         [](Settings &s) {
             const long tenths = std::lround(kDefaultSensitivity * 10.0f) + 1;
             s.sensitivity = static_cast<float>(tenths) / 10.0f;
         },
         [](Settings &s) { s.sensitivity = 7.4f; }},
        {MenuItemId::HorizontalFov, MenuItemId::BigStepDown,
         [](Settings &s) { s.horizontalFov = kDefaultHorizontalFov - 10.0f; },
         [](Settings &s) { s.horizontalFov = 102.0f; }},
        {MenuItemId::ZoomMode, self, [](Settings &s) { s.zoomMode = ZoomMode::Toggle; },
         [](Settings &s) { s.zoomMode = ZoomMode::Hold; }},
        {MenuItemId::FrameLimit, MenuItemId::BigStepUp,
         [](Settings &s) { s.frameLimit = kDefaultFrameLimit + 100; },
         [](Settings &s) { s.frameLimit = 240; }},
        {MenuItemId::Vsync, self, [](Settings &s) { s.vsync = true; },
         [](Settings &s) { s.vsync = false; }},
        {MenuItemId::Fullscreen, self, [](Settings &s) { s.fullscreen = false; },
         [](Settings &s) { s.fullscreen = true; }},
        {MenuItemId::Resolution, MenuItemId::StepUp,
         [](Settings &s) { s.resolution = settingsfiles::kModes[0]; },
         [](Settings &s) { s.resolution = settingsfiles::kModes[2]; }},
        {MenuItemId::Quality, self, [](Settings &s) { s.quality = Quality::Low; },
         [](Settings &s) { s.quality = Quality::High; }},
        {MenuItemId::MasterVolume, MenuItemId::StepDown,
         [](Settings &s) { s.masterVolume = kDefaultMasterVolume - 1; },
         [](Settings &s) { s.masterVolume = 34; }},
        {MenuItemId::SpeedMeter, self, [](Settings &s) { s.speedMeter = true; },
         [](Settings &s) { s.speedMeter = false; }},
        {MenuItemId::Fps, self, [](Settings &s) { s.fps = true; },
         [](Settings &s) { s.fps = false; }},
        // One up, and the last value goes to 1.
        {MenuItemId::TeamSize, self,
         [](Settings &s) { s.teamSize = kDefaultTeamSize % kMaxTeamSize + 1; },
         [](Settings &s) { s.teamSize = 3; }},
        {MenuItemId::Difficulty, self,
         [](Settings &s) { s.difficulty = kDefaultDifficulty % kMaxDifficulty + 1; },
         [](Settings &s) { s.difficulty = 5; }},
        {MenuItemId::Key, self, [](Settings &s) { inputOf(s.keys, Action::Reload) = "H"; },
         [](Settings &s) { inputOf(s.keys, Action::Reload) = "H"; }},
    };
    const settingsfiles::Folder folder = settingsfiles::newFolder("menu_T38");
    const std::filesystem::path path = folder.files / "settings.toml";
    for (const Row &row : rows) {
        CAPTURE(name(row.item));
        for (const bool isDefault : {true, false}) {
            CAPTURE(isDefault);
            const Settings start = isDefault ? Settings{} : ownSettings();
            Settings expected = start;
            (isDefault ? row.fromDefaults : row.fromOwn)(expected);

            const bool isKey = row.item == MenuItemId::Key;
            const bool isSetup =
                row.item == MenuItemId::TeamSize || row.item == MenuItemId::Difficulty;
            Screen screen = Screen::Settings;
            if (isKey) {
                screen = Screen::KeyCapture; // of Reload
            } else if (isSetup) {
                screen = Screen::MatchSetup;
            }
            const MenuState before = reach(screen, Hand::Mouse, start);
            REQUIRE(settingsfiles::text(before.settings) == settingsfiles::text(start));
            MenuState after = isKey ? press(before, "H") : click(before, row.item);
            if (row.change != self) {
                after = step(click(after, row.change), MenuInputKind::Back);
            }
            CHECK(settingsfiles::text(after.settings) == settingsfiles::text(expected));

            // The player sees the change in the row of the setting, and the new key in the row of
            // its action on the screen of the key bindings.
            const int value = isKey ? static_cast<int>(Action::Reload) : 0;
            const auto shown = [&row, value](const MenuState &state) {
                const auto index = static_cast<std::size_t>(indexOf(state, row.item, value));
                const MenuRow shownRow = menuItems(state)[index].row;
                return shownRow.label + " | " + shownRow.value;
            };
            const MenuState listed =
                isKey ? reach(Screen::KeyBindings, Hand::Mouse, start) : before;
            CHECK(shown(after) != shown(listed));

            REQUIRE(saveSettings(settingsfiles::utf8(path), after.settings));
            const settingsfiles::Loaded loaded = settingsfiles::load(folder, path);
            CHECK(settingsfiles::joined(loaded.warnings) == "");
            CHECK(settingsfiles::text(loaded.settings) == settingsfiles::text(expected));
        }
    }
}

// Criterion R4 (PLAN 10, "Exact rules" of plan.md), and the worries "a number passes its limit"
// and "0.1 steps drift so 3.0 becomes 2.9999".
TEST_CASE("numbers: each step is exact and stops at the limits (table: 4 settings with 50 steps up "
          "and down and both limits and 300 random steps of a fixed seed)") {
    std::mt19937 random(38);
    for (const NumberRow &row : numberRows()) {
        CAPTURE(name(row.id));
        MenuState state = adjust(row.id);
        REQUIRE(name(state.screen) == "Adjust");
        int steps = row.start;
        const auto take = [&](const StepRow &stepRow) {
            const int size = stepRow.isBig ? row.big : 1;
            steps = std::clamp(steps + stepRow.sign * size, row.min, row.max);
            state = click(state, stepRow.id);
            CAPTURE(name(stepRow.id));
            CAPTURE(steps);
            Settings expected;
            row.set(expected, steps);
            // REQUIRE: after one wrong step every later one is wrong too.
            REQUIRE(settingsfiles::text(state.settings) == settingsfiles::text(expected));
            REQUIRE(name(state.screen) == "Adjust");
            REQUIRE(selectedName(state) == name(stepRow.id));
        };
        for (int i = 0; i < 50; ++i) {
            take(kSteps[1]);
        }
        for (int i = 0; i < 50; ++i) {
            take(kSteps[2]);
        }
        const int all = (row.max - row.min) / row.big + 2; // big steps from one limit to the other
        for (const StepRow &stepRow : {kSteps[0], kSteps[1], kSteps[3], kSteps[2]}) {
            for (int i = 0; i < all; ++i) {
                take(stepRow);
            }
            CHECK(steps == (stepRow.sign > 0 ? row.max : row.min));
        }
        for (int i = 0; i < 300; ++i) {
            take(kSteps[random() % kSteps.size()]);
        }
    }

    // plan.md: ten small steps from 3.0 give the same `float` as 4.0.
    Settings settings;
    settings.sensitivity = 3.0f;
    MenuState state = adjust(MenuItemId::Sensitivity, settings);
    for (int i = 0; i < 10; ++i) {
        state = click(state, MenuItemId::StepUp);
    }
    CHECK(state.settings.sensitivity == 4.0f);
}

// Criterion R4, second part: a value of the file that is no multiple of the step, and the frame
// limit 0. The worry is "a step from "no limit" gives 10".
TEST_CASE("numbers: a value between two steps is rounded first and no frame limit gives the "
          "default (table: 13 steps)") {
    struct Row {
        MenuItemId setting;
        std::function<void(Settings &)> start;
        MenuItemId step;
        std::function<void(Settings &)> expected;
    };
    const auto sensitivity = [](float value) {
        return [value](Settings &s) { s.sensitivity = value; };
    };
    const auto fov = [](float value) { return [value](Settings &s) { s.horizontalFov = value; }; };
    const auto limit = [](int value) { return [value](Settings &s) { s.frameLimit = value; }; };
    const std::vector<Row> rows = {
        {MenuItemId::Sensitivity, sensitivity(3.14f), MenuItemId::StepUp, sensitivity(3.2f)},
        {MenuItemId::Sensitivity, sensitivity(3.14f), MenuItemId::StepDown, sensitivity(3.0f)},
        {MenuItemId::Sensitivity, sensitivity(3.17f), MenuItemId::StepUp, sensitivity(3.3f)},
        {MenuItemId::Sensitivity, sensitivity(3.17f), MenuItemId::BigStepDown, sensitivity(2.2f)},
        {MenuItemId::HorizontalFov, fov(112.4f), MenuItemId::StepUp, fov(113.0f)},
        {MenuItemId::HorizontalFov, fov(112.6f), MenuItemId::BigStepDown, fov(103.0f)},
        {MenuItemId::FrameLimit, limit(144), MenuItemId::StepUp, limit(150)},
        {MenuItemId::FrameLimit, limit(144), MenuItemId::BigStepUp, limit(240)},
        {MenuItemId::FrameLimit, limit(147), MenuItemId::StepDown, limit(140)},
        {MenuItemId::FrameLimit, limit(0), MenuItemId::StepUp, limit(kDefaultFrameLimit)},
        {MenuItemId::FrameLimit, limit(0), MenuItemId::BigStepUp, limit(kDefaultFrameLimit)},
        {MenuItemId::FrameLimit, limit(0), MenuItemId::StepDown, limit(kDefaultFrameLimit)},
        {MenuItemId::FrameLimit, limit(0), MenuItemId::BigStepDown, limit(kDefaultFrameLimit)},
    };
    for (const Row &row : rows) {
        Settings start;
        row.start(start);
        Settings expected;
        row.expected(expected);
        INFO(name(row.setting), " with the item ", name(row.step), " from:\n",
             settingsfiles::text(start));
        const MenuState state = click(adjust(row.setting, start), row.step);
        CHECK(settingsfiles::text(state.settings) == settingsfiles::text(expected));
    }

    for (const int start : {kMinFrameLimit, kDefaultFrameLimit, 0}) {
        Settings settings;
        settings.frameLimit = start;
        const MenuState state =
            click(adjust(MenuItemId::FrameLimit, settings), MenuItemId::NoLimit);
        settings.frameLimit = 0;
        CHECK(settingsfiles::text(state.settings) == settingsfiles::text(settings));
        CHECK(name(state.screen) == "Adjust");
    }
}

// Criterion R4, third part. SDL lists a size once for each refresh rate, so the list of the app
// holds a size more than once.
TEST_CASE("resolution: the steps go from the desktop mode through each size once and stop at both "
          "ends (table: a list of 7 sizes and an empty one)") {
    using Mode = std::optional<ScreenSize>;
    const std::vector<ScreenSize> listed = {{3840, 2160}, {3840, 2160}, {2560, 1440}, {1920, 1080},
                                            {1920, 1080}, {1920, 1080}, {1600, 900},  {1280, 720},
                                            {1024, 768},  {800, 600}};
    const std::vector<ScreenSize> sizes = {{3840, 2160}, {2560, 1440}, {1920, 1080}, {1600, 900},
                                           {1280, 720},  {1024, 768},  {800, 600}};
    const auto open = [](const std::vector<ScreenSize> &modes) {
        const MenuState main = menuStart(Screen::Main, Settings{}, modes);
        return click(click(main, MenuItemId::OpenSettings), MenuItemId::Resolution);
    };

    std::vector<Mode> places = {std::nullopt};
    places.insert(places.end(), sizes.begin(), sizes.end());
    const int last = static_cast<int>(places.size()) - 1;
    MenuState state = open(listed);
    CHECK(state.displayModes == sizes);
    int place = 0;
    const auto take = [&](MenuItemId id, int distance) {
        place = std::clamp(place + distance, 0, last);
        state = click(state, id);
        CAPTURE(name(id));
        CAPTURE(place);
        Settings expected;
        expected.resolution = places[static_cast<std::size_t>(place)];
        REQUIRE(settingsfiles::text(state.settings) == settingsfiles::text(expected));
    };
    take(MenuItemId::StepDown, -1);
    take(MenuItemId::BigStepDown, -5);
    for (int i = 0; i < last + 1; ++i) {
        take(MenuItemId::StepUp, 1);
    }
    CHECK(place == last);
    for (int i = 0; i < last + 1; ++i) {
        take(MenuItemId::StepDown, -1);
    }
    CHECK(place == 0);
    take(MenuItemId::BigStepUp, 5);
    take(MenuItemId::BigStepUp, 5);
    take(MenuItemId::BigStepDown, -5);
    take(MenuItemId::BigStepDown, -5);

    state = open({});
    for (const StepRow &row : kSteps) {
        state = click(state, row.id);
        CHECK_FALSE(state.settings.resolution.has_value());
    }
}

// Criterion R5, first part (PLAN 10, decision 593).
TEST_CASE("match setup: team size and difficulty go from 1 to 5 and start again at 1") {
    MenuState state = mainMenu(settingsOf(1));
    state.settings.difficulty = 1;
    state = click(state, MenuItemId::Start);
    for (int press = 1; press <= 2 * kMaxTeamSize; ++press) {
        CAPTURE(press);
        state = click(state, MenuItemId::TeamSize);
        CHECK(state.settings.teamSize == press % kMaxTeamSize + 1);
        CHECK(state.settings.difficulty == 1);
    }
    for (int press = 1; press <= 2 * kMaxDifficulty; ++press) {
        CAPTURE(press);
        state = click(state, MenuItemId::Difficulty);
        CHECK(state.settings.difficulty == press % kMaxDifficulty + 1);
        CHECK(state.settings.teamSize == 1);
    }
}

// Criterion R6 (decisions 584 to 586), and the worries "a key of another action is taken away or
// leaves an action with no key", "a refused key traps the player on the screen" and "Esc on the key
// screen binds Escape".
TEST_CASE("key capture: a free input is bound and a used one is refused and the player can always "
          "leave (table: 10 inputs for Reload)") {
    enum class Result : std::uint8_t { Bound, Refused, Nothing, Left };
    struct Row {
        std::string input;
        Result result;
    };
    const std::vector<Row> rows = {
        {"H", Result::Bound},      {"Mouse 4", Result::Bound},
        {"Return", Result::Bound}, {"Up", Result::Bound},
        {"R", Result::Bound},                                       // its own key
        {"W", Result::Refused},    {"Left mouse", Result::Refused}, // beside the item
        {"Tab", Result::Refused},  {"no such key", Result::Nothing},
        {"Escape", Result::Left}, // it is the key of pause, and it goes back
    };
    const MenuState capture = reach(Screen::KeyCapture, Hand::Mouse);
    for (const Row &row : rows) {
        CAPTURE(row.input);
        const MenuState state = press(capture, row.input);
        KeyBindings expected = defaultKeyBindings();
        if (row.result == Result::Bound) {
            inputOf(expected, Action::Reload) = row.input;
        }
        CHECK(settingsfiles::text(state.settings.keys) == settingsfiles::text(expected));
        CHECK(differentInputs(state.settings.keys) == kActionCount);
        const bool stays = row.result == Result::Refused || row.result == Result::Nothing;
        CHECK(name(state.screen) == (stays ? "KeyCapture" : "KeyBindings"));
        CHECK(state.refusedKey == (row.result == Result::Refused ? row.input : ""));
        if (row.result == Result::Nothing) {
            CHECK(state == capture);
        }
        if (!stays) {
            continue;
        }
        // Each way out still works, and the next visit does not show the old key.
        const MenuState bound = press(state, "H");
        CHECK(inputOf(bound.settings.keys, Action::Reload) == "H");
        for (const MenuState &left :
             {bound, press(state, "Escape"), press(state, "Left mouse", 0)}) {
            CHECK(name(left.screen) == "KeyBindings");
            CHECK(left.refusedKey == "");
            CHECK(differentInputs(left.settings.keys) == kActionCount);
        }
    }

    // Escape is free after pause has another key. It still goes back and is never bound.
    Settings settings;
    REQUIRE(bindAction(settings.keys, Action::Pause, "P"));
    const MenuState state = press(reach(Screen::KeyCapture, Hand::Mouse, settings), "Escape");
    CHECK(name(state.screen) == "KeyBindings");
    CHECK(settingsfiles::text(state.settings) == settingsfiles::text(settings));
}

// Criterion R6, second part.
TEST_CASE("key bindings: each action gets the key of its own row and the default keys come back "
          "alone (table: 18 actions)") {
    for (const settingsfiles::ActionRow &row : settingsfiles::actionRows()) {
        CAPTURE(row.name);
        Settings expected = ownSettings();
        const MenuState keys = reach(Screen::KeyBindings, Hand::Mouse, expected);
        const MenuState state =
            press(click(keys, MenuItemId::Key, static_cast<int>(row.action)), "H");
        inputOf(expected.keys, row.action) = "H";
        CHECK(settingsfiles::text(state.settings) == settingsfiles::text(expected));

        expected.keys = defaultKeyBindings();
        const MenuState reset = click(state, MenuItemId::DefaultKeys);
        CHECK(settingsfiles::text(reset.settings) == settingsfiles::text(expected));
        CHECK(name(reset.screen) == "KeyBindings");
    }
}
