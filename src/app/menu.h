#pragma once

#include "app/input.h"
#include "app/options.h"
#include "app/settings.h"
#include "sim/draft.h"
#include "sim/limits.h"
#include "ui/menu_screen.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace p341 {

// The menu state model (PLAN 10, ADR 11): `menuStep` takes a state and one input and returns the
// next state. It has no window, no clock and no file, so a test can drive every screen.

enum class Screen : uint8_t {
    Main,
    MatchSetup,
    Draft,
    Playing,
    Paused,
    Results,
    Settings,
    Adjust,
    KeyBindings,
    KeyCapture,
    Quit, // the program ends
};

enum class MenuItemId : uint8_t {
    Start, // Main
    OpenSettings,
    Quit,
    TeamSize, // MatchSetup
    Difficulty,
    StartDraft,
    Character, // Draft
    Resume,    // Paused
    LeaveMatch,
    MainMenu,    // Results
    Sensitivity, // Settings
    HorizontalFov,
    ZoomMode,
    FrameLimit,
    Vsync,
    Fullscreen,
    Resolution,
    Quality,
    MasterVolume,
    SpeedMeter,
    Fps,
    OpenKeyBindings,
    BigStepUp, // Adjust
    StepUp,
    StepDown,
    BigStepDown,
    NoLimit,
    Key, // KeyBindings
    DefaultKeys,
    Cancel, // KeyCapture
    Back,
};

struct MenuItem {
    MenuItemId id = MenuItemId::Back;
    int value = 0; // Character: its ID. Key: the value of Action. Else 0
    MenuRow row;
};

enum class MenuInputKind : uint8_t { Up, Down, Accept, Back, Click, Key, MatchEnd };

struct MenuInput {
    MenuInputKind kind = MenuInputKind::Accept;
    int item = -1;   // Click: the index in menuItems
    std::string key; // Key: the name of a key or a mouse button
};

struct MenuState {
    Screen screen = Screen::Main;
    int selected = 0; // the index in menuItems
    Settings settings;
    std::vector<ScreenSize> displayModes;          // each size once
    Screen settingsFrom = Screen::Main;            // Main or Paused
    MenuItemId adjusted = MenuItemId::Sensitivity; // the setting of Adjust
    Action rebound = Action::MoveForward;          // the action of KeyCapture
    std::string refusedKey;                        // the last refused key of KeyCapture, or empty
    DraftState draft;
    uint8_t humanCharacter = kNone;
    bool operator==(const MenuState &) const = default;
};

// Playing with a match flag or for a benchmark, else Main.
Screen firstScreen(const Options &options);

MenuState menuStart(Screen first, const Settings &settings,
                    std::span<const ScreenSize> displayModes);

// The items of the screen in their order. A screen with no item gives an empty list.
std::vector<MenuItem> menuItems(const MenuState &state);

// `seed` is that of the match whose draft this step can start.
MenuState menuStep(const MenuState &state, const MenuInput &input, uint64_t seed);

// The input that a press of a key or a mouse button gives. `item` is the item under the mouse, -1:
// none. Empty: the screen does not take the press.
std::optional<MenuInput> menuInputFor(const MenuState &state, std::string_view inputName, int item);

// The match of a finished draft.
Options menuOptions(const MenuState &state);

MenuView menuView(const MenuState &state, int width, int height);

} // namespace p341
