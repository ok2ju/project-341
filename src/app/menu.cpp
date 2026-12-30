#include "app/menu.h"

#include "app/loop.h"
#include "audio/sounds.h"
#include "bots/gunner.h"
#include "core/names.h"
#include "render/camera.h"
#include "sim/character.h"
#include "sim/match_config.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>

namespace p341 {

namespace {

constexpr std::string_view kUp = "Up";
constexpr std::string_view kDown = "Down";
constexpr std::string_view kReturn = "Return";
constexpr std::string_view kKeypadEnter = "Keypad Enter";
constexpr std::string_view kEscape = "Escape";

// The index is the value of Action.
constexpr std::array<std::string_view, kActionCount> kActionLabels{
    "Move forward",   "Move back",     "Move left",     "Move right",
    "Jump",           "Crouch",        "Walk",          "Fire",
    "Reload",         "Zoom",          "Base weapon",   "Signature weapon",
    "Movement skill", "Control skill", "Protect skill", "Scoreboard",
    "Pause",          "Debug overlay",
};

constexpr int kSensitivityStepsPerUnit = 10; // the small step is 0.1
constexpr int kFrameLimitStep = 10;

// A setting with the screen `Adjust`: its two steps and the limits of PLAN 10.
struct NumberRow {
    MenuItemId id;
    std::string_view label;
    std::string_view step; // as the items show it
    std::string_view bigStep;
    double stepsPerUnit; // the small steps in 1 of the value
    int bigSteps;        // the small steps of the big step
    double min;          // of the value
    double max;          // Resolution: the list of the display modes decides
};

constexpr std::array<NumberRow, 5> kNumbers{
    {
        {
            .id = MenuItemId::Sensitivity,
            .label = "Mouse sensitivity",
            .step = "0.1",
            .bigStep = "1",
            .stepsPerUnit = kSensitivityStepsPerUnit,
            .bigSteps = 10,
            .min = kMinSensitivity,
            .max = kMaxSensitivity,
        },
        {
            .id = MenuItemId::HorizontalFov,
            .label = "Field of view",
            .step = "1",
            .bigStep = "10",
            .stepsPerUnit = 1.0,
            .bigSteps = 10,
            .min = kMinHorizontalFov,
            .max = kMaxHorizontalFov,
        },
        {
            .id = MenuItemId::FrameLimit,
            .label = "Frame limit",
            .step = "10",
            .bigStep = "100",
            .stepsPerUnit = 1.0 / kFrameLimitStep,
            .bigSteps = 10,
            .min = kMinFrameLimit,
            .max = kMaxFrameLimit,
        },
        {
            .id = MenuItemId::MasterVolume,
            .label = "Master volume",
            .step = "1",
            .bigStep = "10",
            .stepsPerUnit = 1.0,
            .bigSteps = 10,
            .min = 0.0,
            .max = kMaxMasterVolume,
        },
        {
            .id = MenuItemId::Resolution,
            .label = "Resolution",
            .step = "1",
            .bigStep = "5",
            .stepsPerUnit = 1.0,
            .bigSteps = 5,
            .min = 0.0,
            .max = 0.0,
        },
    },
};

// The settings screen, in the order of PLAN 10.
constexpr std::array<MenuItemId, 11> kSettingItems{
    MenuItemId::Sensitivity, MenuItemId::HorizontalFov, MenuItemId::ZoomMode,
    MenuItemId::FrameLimit,  MenuItemId::Vsync,         MenuItemId::Fullscreen,
    MenuItemId::Resolution,  MenuItemId::Quality,       MenuItemId::MasterVolume,
    MenuItemId::SpeedMeter,  MenuItemId::Fps,
};

const NumberRow *numberRow(MenuItemId id) {
    // A loop, because an iterator of std::array is a pointer only in some standard libraries.
    for (const NumberRow &row : kNumbers) {
        if (row.id == id) {
            return &row;
        }
    }
    return nullptr;
}

// The place of the resolution in the list "desktop, then the display modes". 0 also for a size that
// is not in the list.
int resolutionPlace(const MenuState &state) {
    if (!state.settings.resolution) {
        return 0;
    }
    const auto mode = std::ranges::find(state.displayModes, *state.settings.resolution);
    return mode == state.displayModes.end()
               ? 0
               : static_cast<int>(mode - state.displayModes.begin()) + 1;
}

// A value in whole small steps of `row`.
int wholeSteps(const NumberRow &row, double value) {
    return static_cast<int>(std::lround(value * row.stepsPerUnit));
}

// The adjusted setting, rounded to whole small steps.
int numberSteps(const MenuState &state, const NumberRow &row) {
    const Settings &settings = state.settings;
    switch (state.adjusted) {
    case MenuItemId::Sensitivity:
        return wholeSteps(row, static_cast<double>(settings.sensitivity));
    case MenuItemId::HorizontalFov:
        return wholeSteps(row, static_cast<double>(settings.horizontalFov));
    case MenuItemId::FrameLimit:
        return wholeSteps(row, settings.frameLimit);
    case MenuItemId::MasterVolume:
        return settings.masterVolume;
    default:
        return resolutionPlace(state);
    }
}

void setNumberSteps(MenuState &state, int steps) {
    Settings &settings = state.settings;
    switch (state.adjusted) {
    case MenuItemId::Sensitivity:
        // One division of whole numbers, so that no step adds a rounding error to the last one.
        settings.sensitivity =
            static_cast<float>(steps) / static_cast<float>(kSensitivityStepsPerUnit);
        break;
    case MenuItemId::HorizontalFov:
        settings.horizontalFov = static_cast<float>(steps);
        break;
    case MenuItemId::FrameLimit:
        settings.frameLimit = steps * kFrameLimitStep;
        break;
    case MenuItemId::MasterVolume:
        settings.masterVolume = steps;
        break;
    default:
        settings.resolution = steps == 0 ? std::nullopt
                                         : std::optional<ScreenSize>(state.displayModes.at(
                                               static_cast<std::size_t>(steps) - 1));
        break;
    }
}

// One step of the screen `Adjust`: round, add, limit.
MenuState stepNumber(MenuState state, int direction, bool isBig) {
    const NumberRow *row = numberRow(state.adjusted);
    if (row == nullptr) {
        return state;
    }
    if (state.adjusted == MenuItemId::FrameLimit && state.settings.frameLimit == 0) {
        state.settings.frameLimit = kDefaultFrameLimit; // from "no limit"
        return state;
    }
    const int max = state.adjusted == MenuItemId::Resolution
                        ? static_cast<int>(state.displayModes.size())
                        : wholeSteps(*row, row->max);
    const int steps = numberSteps(state, *row) + (direction * (isBig ? row->bigSteps : 1));
    setNumberSteps(state, std::clamp(steps, wholeSteps(*row, row->min), max));
    return state;
}

std::string_view onOff(bool isOn) { return isOn ? "On" : "Off"; }

// What the row of a setting shows as its value.
std::string settingValue(const Settings &settings, MenuItemId id) {
    switch (id) {
    case MenuItemId::Sensitivity: {
        const long tenths =
            std::lround(static_cast<double>(settings.sensitivity) * kSensitivityStepsPerUnit);
        return std::to_string(tenths / kSensitivityStepsPerUnit) + "." +
               std::to_string(tenths % kSensitivityStepsPerUnit);
    }
    case MenuItemId::HorizontalFov:
        return std::to_string(std::lround(settings.horizontalFov));
    case MenuItemId::ZoomMode:
        return settings.zoomMode == ZoomMode::Hold ? "Hold" : "Toggle";
    case MenuItemId::FrameLimit:
        return settings.frameLimit == 0 ? "No limit" : std::to_string(settings.frameLimit);
    case MenuItemId::Vsync:
        return std::string(onOff(settings.vsync));
    case MenuItemId::Fullscreen:
        return std::string(onOff(settings.fullscreen));
    case MenuItemId::Resolution:
        return settings.resolution ? std::to_string(settings.resolution->width) + "x" +
                                         std::to_string(settings.resolution->height)
                                   : "Desktop";
    case MenuItemId::Quality:
        return settings.quality == Quality::Low ? "Low" : "High";
    case MenuItemId::MasterVolume:
        return std::to_string(settings.masterVolume);
    case MenuItemId::SpeedMeter:
        return std::string(onOff(settings.speedMeter));
    case MenuItemId::Fps:
        return std::string(onOff(settings.fps));
    case MenuItemId::TeamSize:
        return std::to_string(settings.teamSize);
    case MenuItemId::Difficulty:
        return std::to_string(settings.difficulty);
    default:
        return {};
    }
}

std::string_view settingLabel(MenuItemId id) {
    if (const NumberRow *row = numberRow(id)) {
        return row->label;
    }
    switch (id) {
    case MenuItemId::ZoomMode:
        return "Zoom mode";
    case MenuItemId::Vsync:
        return "Vsync";
    case MenuItemId::Fullscreen:
        return "Fullscreen";
    case MenuItemId::Quality:
        return "Quality";
    case MenuItemId::SpeedMeter:
        return "Speed meter";
    case MenuItemId::Fps:
        return "FPS counter";
    case MenuItemId::TeamSize:
        return "Team size";
    case MenuItemId::Difficulty:
        return "Bot difficulty";
    default:
        return {};
    }
}

std::string_view actionLabel(Action action) {
    return kActionLabels.at(static_cast<std::size_t>(action));
}

MenuItem makeItem(MenuItemId id, int value, std::string_view label, std::string rowValue = {},
                  bool isEnabled = true) {
    MenuItem item;
    item.id = id;
    item.value = value;
    item.row.label = std::string(label);
    item.row.value = std::move(rowValue);
    item.row.enabled = isEnabled;
    return item;
}

MenuItem plainItem(MenuItemId id, std::string_view label) { return makeItem(id, 0, label); }

MenuItem settingItem(const Settings &settings, MenuItemId id) {
    return makeItem(id, 0, settingLabel(id), settingValue(settings, id));
}

bool isDraftDone(const DraftState &draft) { return draftTurn(draft).action == DraftAction::Done; }

// Who has the character: "banned by A", "picked by B". Empty for a free one.
std::string ownerText(const DraftState &draft, uint8_t character) {
    for (std::size_t team = 0; team < std::size_t{kTeamCount}; ++team) {
        const std::string name = team == 0 ? "A" : "B";
        if (std::ranges::find(draft.bans.at(team), character) != draft.bans.at(team).end()) {
            return "banned by " + name;
        }
        if (std::ranges::find(draft.picks.at(team), character) != draft.picks.at(team).end()) {
            return "picked by " + name;
        }
    }
    return {};
}

MenuItem characterItem(uint8_t character, std::string owner) {
    const bool isFree = owner.empty();
    return makeItem(MenuItemId::Character, int{character}, characterTable()[character].codeName,
                    std::move(owner), isFree);
}

// While turns are left: the roster in its order, so no row changes its place. Then the picks of
// team A, for the human to take one.
std::vector<MenuItem> draftItems(const DraftState &draft) {
    std::vector<MenuItem> items;
    if (isDraftDone(draft)) {
        for (const uint8_t pick : draft.picks[0]) {
            if (pick < characterTable().size()) {
                items.push_back(characterItem(pick, {}));
            }
        }
    } else {
        for (std::size_t id = 0; id < characterTable().size(); ++id) {
            const auto character = static_cast<uint8_t>(id);
            items.push_back(characterItem(character, ownerText(draft, character)));
        }
    }
    items.push_back(plainItem(MenuItemId::Back, "Back"));
    return items;
}

std::vector<MenuItem> adjustItems(MenuItemId adjusted) {
    const NumberRow *row = numberRow(adjusted);
    if (row == nullptr) {
        return {plainItem(MenuItemId::Back, "Back")};
    }
    const std::string step(row->step);
    const std::string bigStep(row->bigStep);
    std::vector<MenuItem> items = {
        plainItem(MenuItemId::BigStepUp, "+" + bigStep),
        plainItem(MenuItemId::StepUp, "+" + step),
        plainItem(MenuItemId::StepDown, "-" + step),
        plainItem(MenuItemId::BigStepDown, "-" + bigStep),
    };
    if (adjusted == MenuItemId::FrameLimit) {
        items.push_back(plainItem(MenuItemId::NoLimit, "No limit"));
    }
    items.push_back(plainItem(MenuItemId::Back, "Back"));
    return items;
}

// The first enabled item at `from` or below it, with a wrap. 0 when there is none.
int enabledFrom(const std::vector<MenuItem> &items, int from) {
    const int count = static_cast<int>(items.size());
    for (int i = 0; i < count; ++i) {
        const int index = (((from + i) % count) + count) % count;
        if (items[static_cast<std::size_t>(index)].row.enabled) {
            return index;
        }
    }
    return 0;
}

// A new screen selects its first enabled item.
MenuState open(MenuState state, Screen screen) {
    state.screen = screen;
    state.selected = enabledFrom(menuItems(state), 0);
    return state;
}

// The way back to a screen: the item that opened the other screen is selected again.
MenuState openAt(MenuState state, Screen screen, MenuItemId id, int value = 0) {
    state.screen = screen;
    const std::vector<MenuItem> items = menuItems(state);
    const auto item = std::ranges::find_if(
        items, [id, value](const MenuItem &row) { return row.id == id && row.value == value; });
    state.selected =
        item == items.end() ? enabledFrom(items, 0) : static_cast<int>(item - items.begin());
    return state;
}

MenuState goBack(MenuState state) {
    switch (state.screen) {
    case Screen::MatchSetup:
    case Screen::Results:
        return open(std::move(state), Screen::Main);
    case Screen::Draft:
        state.draft = {};
        state.humanCharacter = kNone;
        return open(std::move(state), Screen::MatchSetup);
    case Screen::Playing:
        return open(std::move(state), Screen::Paused);
    case Screen::Paused:
        return open(std::move(state), Screen::Playing);
    case Screen::Settings:
        return openAt(state, state.settingsFrom, MenuItemId::OpenSettings);
    case Screen::Adjust:
        return openAt(state, Screen::Settings, state.adjusted);
    case Screen::KeyBindings:
        return openAt(std::move(state), Screen::Settings, MenuItemId::OpenKeyBindings);
    case Screen::KeyCapture:
        state.refusedKey.clear();
        return openAt(state, Screen::KeyBindings, MenuItemId::Key, static_cast<int>(state.rebound));
    case Screen::Main:
    case Screen::Quit:
        break;
    }
    return state;
}

// The bot captain of team B takes its turns at once. A roster with no free character ends the
// loop, so it cannot hang.
void runBotTurns(DraftState &draft) {
    const std::span<const CharacterRow> roster = characterTable();
    while (!isDraftDone(draft) && draftTurn(draft).team == 1) {
        const std::optional<DraftState> next =
            draftApply(draft, roster, draftBotChoice(draft, roster));
        if (!next) {
            return;
        }
        draft = *next;
    }
}

MenuState chooseCharacter(MenuState state, uint8_t character) {
    if (isDraftDone(state.draft)) {
        state.humanCharacter = character;
        return open(std::move(state), Screen::Playing);
    }
    const std::optional<DraftState> next = draftApply(state.draft, characterTable(), character);
    if (!next) {
        return state;
    }
    state.draft = *next;
    runBotTurns(state.draft);
    // The chosen row is now disabled, and a finished draft has a new list.
    state.selected = enabledFrom(menuItems(state), isDraftDone(state.draft) ? 0 : state.selected);
    return state;
}

// What the selected, enabled item `item` does.
MenuState act(MenuState state, const MenuItem &item, uint64_t seed) {
    Settings &settings = state.settings;
    switch (item.id) {
    case MenuItemId::Start:
        return open(std::move(state), Screen::MatchSetup);
    case MenuItemId::OpenSettings:
        state.settingsFrom = state.screen;
        return open(std::move(state), Screen::Settings);
    case MenuItemId::Quit:
        return open(std::move(state), Screen::Quit);
    case MenuItemId::TeamSize:
        settings.teamSize = (settings.teamSize % kMaxTeamSize) + 1;
        break;
    case MenuItemId::Difficulty:
        settings.difficulty = (settings.difficulty % kMaxDifficulty) + 1;
        break;
    case MenuItemId::StartDraft:
        state.draft = draftStart(seed, settings.teamSize, MatchConfig{}.bansPerTeam);
        runBotTurns(state.draft);
        state.humanCharacter = kNone;
        return open(std::move(state), Screen::Draft);
    case MenuItemId::Character:
        return chooseCharacter(std::move(state), static_cast<uint8_t>(item.value));
    case MenuItemId::Resume:
        return open(std::move(state), Screen::Playing);
    case MenuItemId::LeaveMatch:
    case MenuItemId::MainMenu:
        return open(std::move(state), Screen::Main);
    case MenuItemId::Sensitivity:
    case MenuItemId::HorizontalFov:
    case MenuItemId::FrameLimit:
    case MenuItemId::Resolution:
    case MenuItemId::MasterVolume:
        state.adjusted = item.id;
        return open(std::move(state), Screen::Adjust);
    case MenuItemId::ZoomMode:
        settings.zoomMode = settings.zoomMode == ZoomMode::Hold ? ZoomMode::Toggle : ZoomMode::Hold;
        break;
    case MenuItemId::Vsync:
        settings.vsync = !settings.vsync;
        break;
    case MenuItemId::Fullscreen:
        settings.fullscreen = !settings.fullscreen;
        break;
    case MenuItemId::Quality:
        settings.quality = settings.quality == Quality::Low ? Quality::High : Quality::Low;
        break;
    case MenuItemId::SpeedMeter:
        settings.speedMeter = !settings.speedMeter;
        break;
    case MenuItemId::Fps:
        settings.fps = !settings.fps;
        break;
    case MenuItemId::OpenKeyBindings:
        return open(std::move(state), Screen::KeyBindings);
    case MenuItemId::BigStepUp:
        return stepNumber(std::move(state), 1, true);
    case MenuItemId::StepUp:
        return stepNumber(std::move(state), 1, false);
    case MenuItemId::StepDown:
        return stepNumber(std::move(state), -1, false);
    case MenuItemId::BigStepDown:
        return stepNumber(std::move(state), -1, true);
    case MenuItemId::NoLimit:
        settings.frameLimit = 0;
        break;
    case MenuItemId::Key:
        state.rebound = static_cast<Action>(item.value);
        state.refusedKey.clear();
        return open(std::move(state), Screen::KeyCapture);
    case MenuItemId::DefaultKeys:
        settings.keys = defaultKeyBindings();
        break;
    case MenuItemId::Cancel:
    case MenuItemId::Back:
        return goBack(std::move(state));
    }
    return state;
}

// Up and Down: the next enabled item in `direction`, with a wrap.
MenuState moveSelection(MenuState state, int direction) {
    const std::vector<MenuItem> items = menuItems(state);
    const int count = static_cast<int>(items.size());
    for (int i = 1; i <= count; ++i) {
        const int index = (((state.selected + (direction * i)) % count) + count) % count;
        if (items[static_cast<std::size_t>(index)].row.enabled) {
            state.selected = index;
            break;
        }
    }
    return state;
}

// The key screen: a free input, or the own input of the action, is bound and the screen closes. An
// input of another action stays refused on the screen.
MenuState captureKey(MenuState state, std::string_view key) {
    const std::optional<std::string> name = inputName(key);
    if (!name) {
        return state;
    }
    if (!bindAction(state.settings.keys, state.rebound, *name)) {
        state.refusedKey = *name;
        return state;
    }
    return goBack(std::move(state));
}

std::string_view draftNote(const DraftState &draft) {
    switch (draftTurn(draft).action) {
    case DraftAction::Ban:
        return "Ban a character";
    case DraftAction::Pick:
        return "Pick a character for your team";
    case DraftAction::Done:
        break;
    }
    return "Choose the character that you play";
}

} // namespace

Screen firstScreen(const Options &options) {
    return options.matchFlag || options.benchmark ? Screen::Playing : Screen::Main;
}

MenuState menuStart(Screen first, const Settings &settings,
                    std::span<const ScreenSize> displayModes) {
    MenuState state;
    state.settings = settings;
    for (const ScreenSize &mode : displayModes) {
        if (std::ranges::find(state.displayModes, mode) == state.displayModes.end()) {
            state.displayModes.push_back(mode);
        }
    }
    return open(std::move(state), first);
}

std::vector<MenuItem> menuItems(const MenuState &state) {
    const Settings &settings = state.settings;
    switch (state.screen) {
    case Screen::Main:
        return {
            plainItem(MenuItemId::Start, "Play"),
            plainItem(MenuItemId::OpenSettings, "Settings"),
            plainItem(MenuItemId::Quit, "Quit"),
        };
    case Screen::MatchSetup:
        return {
            settingItem(settings, MenuItemId::TeamSize),
            settingItem(settings, MenuItemId::Difficulty),
            plainItem(MenuItemId::StartDraft, "Start the draft"),
            plainItem(MenuItemId::Back, "Back"),
        };
    case Screen::Draft:
        return draftItems(state.draft);
    case Screen::Paused:
        return {
            plainItem(MenuItemId::Resume, "Resume"),
            plainItem(MenuItemId::OpenSettings, "Settings"),
            plainItem(MenuItemId::LeaveMatch, "Leave the match"),
        };
    case Screen::Results:
        return {plainItem(MenuItemId::MainMenu, "Main menu")};
    case Screen::Settings: {
        std::vector<MenuItem> items;
        items.reserve(kSettingItems.size() + 2);
        for (const MenuItemId id : kSettingItems) {
            items.push_back(settingItem(settings, id));
        }
        items.push_back(plainItem(MenuItemId::OpenKeyBindings, "Key bindings"));
        items.push_back(plainItem(MenuItemId::Back, "Back"));
        return items;
    }
    case Screen::Adjust:
        return adjustItems(state.adjusted);
    case Screen::KeyBindings: {
        std::vector<MenuItem> items;
        for (int action = 0; action < kActionCount; ++action) {
            const auto index = static_cast<std::size_t>(action);
            items.push_back(makeItem(MenuItemId::Key, action, kActionLabels.at(index),
                                     settings.keys.inputs.at(index)));
        }
        items.push_back(plainItem(MenuItemId::DefaultKeys, "Default keys"));
        items.push_back(plainItem(MenuItemId::Back, "Back"));
        return items;
    }
    case Screen::KeyCapture:
        return {plainItem(MenuItemId::Cancel, "Cancel")};
    case Screen::Playing:
    case Screen::Quit:
        break;
    }
    return {};
}

MenuState menuStep(const MenuState &state, const MenuInput &input, uint64_t seed) {
    const std::vector<MenuItem> items = menuItems(state);
    const auto enabledItem = [&items](int index) -> const MenuItem * {
        if (index < 0 || static_cast<std::size_t>(index) >= items.size() ||
            !items[static_cast<std::size_t>(index)].row.enabled) {
            return nullptr;
        }
        return &items[static_cast<std::size_t>(index)];
    };
    switch (input.kind) {
    case MenuInputKind::Up:
        return moveSelection(state, -1);
    case MenuInputKind::Down:
        return moveSelection(state, 1);
    case MenuInputKind::Accept:
        if (const MenuItem *item = enabledItem(state.selected)) {
            return act(state, *item, seed);
        }
        break;
    case MenuInputKind::Click:
        if (const MenuItem *item = enabledItem(input.item)) {
            MenuState next = state;
            next.selected = input.item;
            return act(std::move(next), *item, seed);
        }
        break;
    case MenuInputKind::Back:
        return goBack(state);
    case MenuInputKind::Key:
        if (state.screen == Screen::KeyCapture) {
            return captureKey(state, input.key);
        }
        break;
    case MenuInputKind::MatchEnd:
        if (state.screen == Screen::Playing) {
            return open(state, Screen::Results);
        }
        break;
    }
    return state;
}

std::optional<MenuInput> menuInputFor(const MenuState &state, std::string_view inputName,
                                      int item) {
    const auto made = [](MenuInputKind kind) { return MenuInput{.kind = kind}; };
    if (state.screen == Screen::Playing) {
        // Only the pause action, on the key or the mouse button that it has (decision 585).
        if (boundAction(state.settings.keys, inputName) == Action::Pause) {
            return made(MenuInputKind::Back);
        }
        return std::nullopt;
    }
    if (inputName == mouseButtonName(MouseButton::Left) && item >= 0) {
        return MenuInput{.kind = MenuInputKind::Click, .item = item};
    }
    if (inputName == kEscape) {
        return made(MenuInputKind::Back); // fixed in a menu, whatever key pause has
    }
    if (state.screen == Screen::KeyCapture) {
        return MenuInput{.kind = MenuInputKind::Key, .key = std::string(inputName)};
    }
    if (inputName == kUp) {
        return made(MenuInputKind::Up);
    }
    if (inputName == kDown) {
        return made(MenuInputKind::Down);
    }
    if (inputName == kReturn || inputName == kKeypadEnter) {
        return made(MenuInputKind::Accept);
    }
    return std::nullopt;
}

Options menuOptions(const MenuState &state) {
    Options options;
    options.teamSize = state.settings.teamSize;
    options.difficultyA = state.settings.difficulty;
    options.difficultyB = state.settings.difficulty;
    options.seed = state.draft.seed;
    const std::array<uint8_t, kMaxPlayers> characters =
        draftCharacters(state.draft, state.humanCharacter);
    const auto teamSize = std::clamp(options.teamSize, 0, kMaxTeamSize);
    options.charactersA.assign(characters.begin(), characters.begin() + teamSize);
    options.charactersB.assign(characters.begin() + kMaxTeamSize,
                               characters.begin() + kMaxTeamSize + teamSize);
    return options;
}

MenuView menuView(const MenuState &state, int width, int height) {
    MenuView view;
    switch (state.screen) {
    case Screen::Main:
        view.title = kDisplayName;
        break;
    case Screen::MatchSetup:
        view.title = "Match setup";
        break;
    case Screen::Draft:
        view.title = "Draft";
        view.note = std::string(draftNote(state.draft));
        view.draft = state.draft;
        break;
    case Screen::Paused:
        view.title = "Paused";
        break;
    case Screen::Results:
        view.underScoreboard = true;
        break;
    case Screen::Settings:
        view.title = "Settings";
        break;
    case Screen::Adjust:
        view.title = settingLabel(state.adjusted);
        view.note = settingValue(state.settings, state.adjusted);
        break;
    case Screen::KeyBindings:
        view.title = "Key bindings";
        break;
    case Screen::KeyCapture:
        view.title = "Press a key or a mouse button";
        view.note = std::string(actionLabel(state.rebound));
        if (const std::optional<Action> owner =
                boundAction(state.settings.keys, state.refusedKey)) {
            view.note += ": " + state.refusedKey + " is the key of \"" +
                         std::string(actionLabel(*owner)) + "\"";
        }
        break;
    case Screen::Playing:
    case Screen::Quit:
        break;
    }
    for (MenuItem &item : menuItems(state)) {
        view.rows.push_back(std::move(item.row));
    }
    view.selected = state.selected;
    view.width = width;
    view.height = height;
    return view;
}

} // namespace p341
