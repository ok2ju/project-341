#pragma once

// Helpers for the tests of T38: the names of the screens and the items, an input through
// `menuInputFor`, a way to every screen with one hand, and the draft that the screen must show.
//
// "Rules for the tests" of plan.md: a test finds an item by its `id` and `value` and never by its
// text. Titles, notes and labels are free. The settings files come from T37.

#include <doctest/doctest.h>

// The new header of plan.md stands first. Until ship step 1 it is the first compiler error of each
// file that includes this one.
#include "app/menu.h"

#include "app/input.h"
#include "app/options.h"
#include "app/settings.h"
#include "sim/character.h"
#include "sim/draft.h"
#include "sim/limits.h"
#include "sim/match_config.h"

#include "acceptance/T37-settings/settings_files.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace menus {

using Ids = std::vector<std::uint8_t>;

inline constexpr std::uint64_t kSeed = 341;
// The seed of every step that must not start a draft. A draft with it shows a wrong use.
inline constexpr std::uint64_t kOtherSeed = 990099;

inline constexpr const char *kPauseButton = "Mouse 4"; // plan.md, criterion A1

// --- Names ---------------------------------------------------------------------------------------

inline constexpr std::array<p341::Screen, 11> kScreens{
    p341::Screen::Main,       p341::Screen::MatchSetup, p341::Screen::Draft,
    p341::Screen::Playing,    p341::Screen::Paused,     p341::Screen::Results,
    p341::Screen::Settings,   p341::Screen::Adjust,     p341::Screen::KeyBindings,
    p341::Screen::KeyCapture, p341::Screen::Quit,
};

inline std::string name(p341::Screen screen) {
    using p341::Screen;
    switch (screen) {
    case Screen::Main:
        return "Main";
    case Screen::MatchSetup:
        return "MatchSetup";
    case Screen::Draft:
        return "Draft";
    case Screen::Playing:
        return "Playing";
    case Screen::Paused:
        return "Paused";
    case Screen::Results:
        return "Results";
    case Screen::Settings:
        return "Settings";
    case Screen::Adjust:
        return "Adjust";
    case Screen::KeyBindings:
        return "KeyBindings";
    case Screen::KeyCapture:
        return "KeyCapture";
    case Screen::Quit:
        return "Quit";
    }
    return "?";
}

inline std::string name(p341::MenuItemId id) {
    using p341::MenuItemId;
    switch (id) {
    case MenuItemId::Start:
        return "Start";
    case MenuItemId::OpenSettings:
        return "OpenSettings";
    case MenuItemId::Quit:
        return "Quit";
    case MenuItemId::TeamSize:
        return "TeamSize";
    case MenuItemId::Difficulty:
        return "Difficulty";
    case MenuItemId::StartDraft:
        return "StartDraft";
    case MenuItemId::Character:
        return "Character";
    case MenuItemId::Resume:
        return "Resume";
    case MenuItemId::LeaveMatch:
        return "LeaveMatch";
    case MenuItemId::MainMenu:
        return "MainMenu";
    case MenuItemId::Sensitivity:
        return "Sensitivity";
    case MenuItemId::HorizontalFov:
        return "HorizontalFov";
    case MenuItemId::ZoomMode:
        return "ZoomMode";
    case MenuItemId::FrameLimit:
        return "FrameLimit";
    case MenuItemId::Vsync:
        return "Vsync";
    case MenuItemId::Fullscreen:
        return "Fullscreen";
    case MenuItemId::Resolution:
        return "Resolution";
    case MenuItemId::Quality:
        return "Quality";
    case MenuItemId::MasterVolume:
        return "MasterVolume";
    case MenuItemId::SpeedMeter:
        return "SpeedMeter";
    case MenuItemId::Fps:
        return "Fps";
    case MenuItemId::OpenKeyBindings:
        return "OpenKeyBindings";
    case MenuItemId::BigStepUp:
        return "BigStepUp";
    case MenuItemId::StepUp:
        return "StepUp";
    case MenuItemId::StepDown:
        return "StepDown";
    case MenuItemId::BigStepDown:
        return "BigStepDown";
    case MenuItemId::NoLimit:
        return "NoLimit";
    case MenuItemId::Key:
        return "Key";
    case MenuItemId::DefaultKeys:
        return "DefaultKeys";
    case MenuItemId::Cancel:
        return "Cancel";
    case MenuItemId::Back:
        return "Back";
    }
    return "?";
}

// "Back", or "Character 3" and "Key 0" for an item with a value.
inline std::string name(const p341::MenuItem &item) {
    const bool hasValue = item.id == p341::MenuItemId::Character ||
                          item.id == p341::MenuItemId::Key || item.value != 0;
    return name(item.id) + (hasValue ? " " + std::to_string(item.value) : "");
}

// The items of the screen in their order: "Start, OpenSettings, Quit".
inline std::string itemNames(const p341::MenuState &state) {
    std::string names;
    for (const p341::MenuItem &item : p341::menuItems(state)) {
        names += (names.empty() ? "" : ", ") + name(item);
    }
    return names;
}

// The name of the selected item. "none" when the index is outside the list.
inline std::string selectedName(const p341::MenuState &state) {
    const std::vector<p341::MenuItem> items = p341::menuItems(state);
    if (state.selected < 0 || static_cast<std::size_t>(state.selected) >= items.size()) {
        return "none";
    }
    return name(items[static_cast<std::size_t>(state.selected)]);
}

// --- Items ---------------------------------------------------------------------------------------

inline bool isEnabled(const p341::MenuState &state, int index) {
    const std::vector<p341::MenuItem> items = p341::menuItems(state);
    return index >= 0 && static_cast<std::size_t>(index) < items.size() &&
           items[static_cast<std::size_t>(index)].row.enabled;
}

// The first enabled item at `from` or below it, with a wrap. -1: none.
inline int enabledFrom(const p341::MenuState &state, int from) {
    const int count = static_cast<int>(p341::menuItems(state).size());
    for (int i = 0; i < count; ++i) {
        const int index = (from + i) % count;
        if (isEnabled(state, index)) {
            return index;
        }
    }
    return -1;
}

// The index of the item. It must be on the screen exactly once.
inline int indexOf(const p341::MenuState &state, p341::MenuItemId id, int value = 0) {
    const std::vector<p341::MenuItem> items = p341::menuItems(state);
    int found = -1;
    int count = 0;
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (items[i].id == id && items[i].value == value) {
            found = static_cast<int>(i);
            ++count;
        }
    }
    INFO("the item ", name(id), " ", value, " on the screen ", name(state.screen),
         " with: ", itemNames(state));
    REQUIRE(count == 1);
    return found;
}

// --- Inputs --------------------------------------------------------------------------------------

inline p341::MenuState step(const p341::MenuState &state, p341::MenuInputKind kind, int item = -1,
                            std::string_view key = "", std::uint64_t seed = kOtherSeed) {
    const p341::MenuInput input{.kind = kind, .item = item, .key = std::string(key)};
    return p341::menuStep(state, input, seed);
}

inline p341::MenuState click(const p341::MenuState &state, p341::MenuItemId id, int value = 0,
                             std::uint64_t seed = kOtherSeed) {
    return step(state, p341::MenuInputKind::Click, indexOf(state, id, value), "", seed);
}

// The press of a key or a mouse button, as the app sends it. It must be an input of the menu.
inline p341::MenuState press(const p341::MenuState &state, const std::string &input, int item = -1,
                             std::uint64_t seed = kOtherSeed) {
    const std::optional<p341::MenuInput> made = p341::menuInputFor(state, input, item);
    INFO("the input ", input, " on the screen ", name(state.screen));
    REQUIRE(made.has_value());
    return p341::menuStep(state, *made, seed);
}

enum class Hand : std::uint8_t { Keyboard, Mouse };

inline std::string name(Hand hand) { return hand == Hand::Keyboard ? "keyboard" : "mouse"; }

// Uses the item with one hand: `Down` and `Return`, or a click.
inline p341::MenuState choose(p341::MenuState state, Hand hand, p341::MenuItemId id, int value = 0,
                              std::uint64_t seed = kOtherSeed) {
    const int index = indexOf(state, id, value);
    if (hand == Hand::Mouse) {
        return press(state, "Left mouse", index, seed);
    }
    const std::size_t count = p341::menuItems(state).size();
    for (std::size_t i = 0; i < count && state.selected != index; ++i) {
        state = press(state, "Down");
    }
    INFO("the keyboard reaches ", name(id), " ", value, " on the screen ", name(state.screen));
    REQUIRE(state.selected == index);
    return press(state, "Return", -1, seed);
}

// --- The draft -----------------------------------------------------------------------------------

inline bool isDraftDone(const p341::DraftState &draft) {
    return p341::draftTurn(draft).action == p341::DraftAction::Done;
}

// The characters that nobody banned or took, from the lists of the draft.
inline Ids freeCharacters(const p341::DraftState &draft) {
    std::vector<bool> isUsed(p341::characterTable().size(), false);
    const auto use = [&isUsed](std::uint8_t id) {
        if (id != p341::kNone) {
            isUsed.at(id) = true;
        }
    };
    for (std::size_t team = 0; team < std::size_t{p341::kTeamCount}; ++team) {
        for (const std::uint8_t id : draft.bans.at(team)) {
            use(id);
        }
        for (const std::uint8_t id : draft.picks.at(team)) {
            use(id);
        }
    }
    Ids free;
    for (std::size_t id = 0; id < isUsed.size(); ++id) {
        if (!isUsed[id]) {
            free.push_back(static_cast<std::uint8_t>(id));
        }
    }
    return free;
}

// The first `teamSize` picks of a team.
inline Ids picksOf(const p341::DraftState &draft, int team, int teamSize) {
    const auto &picks = draft.picks.at(static_cast<std::size_t>(team));
    return {picks.begin(), picks.begin() + teamSize};
}

// The draft of PLAN 15 without a menu: the human makes the choices of team A, and the bot captain
// makes those of team B as soon as it has the turn.
class ExpectedDraft {
  public:
    ExpectedDraft(std::uint64_t seed, int teamSize)
        : draft(p341::draftStart(seed, teamSize, p341::MatchConfig{}.bansPerTeam)) {
        runBot();
    }

    void choose(std::uint8_t character) {
        REQUIRE(int{p341::draftTurn(draft).team} == 0);
        apply(character);
        runBot();
    }

    const p341::DraftState &state() const { return draft; }

  private:
    void runBot() {
        while (!isDraftDone(draft) && p341::draftTurn(draft).team == 1) {
            apply(p341::draftBotChoice(draft, p341::characterTable()));
        }
    }

    void apply(std::uint8_t character) {
        const auto next = p341::draftApply(draft, p341::characterTable(), character);
        REQUIRE(next.has_value());
        draft = *next;
    }

    p341::DraftState draft;
};

// The bans and the picks of both teams as text, for a message: "ban 3 / 7, pick 1 2 / 4 5".
inline std::string text(const p341::DraftState &draft) {
    const auto listed = [](const auto &ids) {
        std::string line;
        for (const std::uint8_t id : ids) {
            if (id != p341::kNone) {
                line += (line.empty() ? "" : " ") + std::to_string(int{id});
            }
        }
        return line;
    };
    return "ban " + listed(draft.bans[0]) + " / " + listed(draft.bans[1]) + ", pick " +
           listed(draft.picks[0]) + " / " + listed(draft.picks[1]);
}

inline std::string text(const Ids &ids) {
    std::string line;
    for (const std::uint8_t id : ids) {
        line += (line.empty() ? "" : " ") + std::to_string(int{id});
    }
    return line;
}

// --- The way to a screen -------------------------------------------------------------------------

inline p341::MenuState mainMenu(const p341::Settings &settings = {}) {
    return p341::menuStart(p341::Screen::Main, settings, settingsfiles::kModes);
}

// The settings with another team size.
inline p341::Settings settingsOf(int teamSize) {
    p341::Settings settings;
    settings.teamSize = teamSize;
    return settings;
}

// From the main menu to the start of a draft with `seed`.
inline p341::MenuState startDraft(const p341::MenuState &main, Hand hand,
                                  std::uint64_t seed = kSeed) {
    const p341::MenuState setup = choose(main, hand, p341::MenuItemId::Start);
    return choose(setup, hand, p341::MenuItemId::StartDraft, 0, seed);
}

// Takes the first free character for each turn of the human.
inline p341::MenuState finishDraft(p341::MenuState state, Hand hand) {
    for (int turn = 0; turn < p341::kMaxDraftTurns && !isDraftDone(state.draft); ++turn) {
        const Ids free = freeCharacters(state.draft);
        REQUIRE_FALSE(free.empty());
        state = choose(state, hand, p341::MenuItemId::Character, int{free.front()});
    }
    REQUIRE(isDraftDone(state.draft));
    return state;
}

// From the main menu through a draft into the match, with the first pick for the human.
inline p341::MenuState play(const p341::MenuState &main, Hand hand, std::uint64_t seed = kSeed) {
    const p341::MenuState done = finishDraft(startDraft(main, hand, seed), hand);
    return choose(done, hand, p341::MenuItemId::Character, int{done.draft.picks[0][0]});
}

// The press of the input that the pause action has.
inline p341::MenuState pause(const p341::MenuState &playing) {
    return press(playing, settingsfiles::inputOf(playing.settings.keys, p341::Action::Pause));
}

inline constexpr int kPauseAction = static_cast<int>(p341::Action::Pause);

// From a new start of the program to `screen`, with one hand only. The mouse hand first gives the
// pause action a mouse button.
inline p341::MenuState reach(p341::Screen screen, Hand hand, const p341::Settings &settings = {}) {
    using p341::MenuItemId;
    using p341::Screen;
    const p341::MenuState main = mainMenu(settings);
    switch (screen) {
    case Screen::Main:
        return main;
    case Screen::MatchSetup:
        return choose(main, hand, MenuItemId::Start);
    case Screen::Draft:
        return startDraft(main, hand);
    case Screen::Playing:
        return play(main, hand);
    case Screen::Paused: {
        if (hand == Hand::Keyboard) {
            return pause(play(main, hand));
        }
        const p341::MenuState capture =
            choose(reach(Screen::KeyBindings, hand, settings), hand, MenuItemId::Key, kPauseAction);
        const p341::MenuState bound = press(capture, kPauseButton);
        const p341::MenuState back =
            choose(choose(bound, hand, MenuItemId::Back), hand, MenuItemId::Back);
        const p341::MenuState playing = play(back, hand);
        REQUIRE(settingsfiles::inputOf(playing.settings.keys, p341::Action::Pause) == kPauseButton);
        return pause(playing);
    }
    case Screen::Results:
        return step(play(main, hand), p341::MenuInputKind::MatchEnd);
    case Screen::Settings:
        return choose(main, hand, MenuItemId::OpenSettings);
    case Screen::Adjust:
        return choose(reach(Screen::Settings, hand, settings), hand, MenuItemId::Sensitivity);
    case Screen::KeyBindings:
        return choose(reach(Screen::Settings, hand, settings), hand, MenuItemId::OpenKeyBindings);
    case Screen::KeyCapture:
        return choose(reach(Screen::KeyBindings, hand, settings), hand, MenuItemId::Key,
                      static_cast<int>(p341::Action::Reload));
    case Screen::Quit:
        return choose(main, hand, MenuItemId::Quit);
    }
    return main;
}

} // namespace menus
