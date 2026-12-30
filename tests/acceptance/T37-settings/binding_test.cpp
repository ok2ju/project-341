#include "settings_files.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace p341;
using namespace settingsfiles;

namespace {

constexpr std::array kMouseButtons{MouseButton::Left, MouseButton::Right, MouseButton::Middle,
                                   MouseButton::X1, MouseButton::X2};

std::string upper(std::string text) {
    std::ranges::transform(text, text.begin(),
                           [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return text;
}

std::string lower(std::string text) {
    std::ranges::transform(text, text.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

std::size_t differentInputs(const KeyBindings &keys) {
    return std::set<std::string>(keys.inputs.begin(), keys.inputs.end()).size();
}

// Lines of the table `keys`: the name of the action in the file, and the input.
using KeyLines = std::vector<std::pair<std::string, std::string>>;

std::string keysText(const KeyLines &keys) {
    std::vector<Line> lines = {{"sensitivity", "7.25"}};
    for (const auto &[name, input] : keys) {
        lines.push_back({"keys." + name, "'" + input + "'"});
    }
    return tomlText(lines);
}

} // namespace

// "Exact rules": the names of the inputs.
TEST_CASE("input names: any case gives the exact name and an unknown text gives none") {
    CHECK(mouseButtonName(MouseButton::Left) == "Left mouse");
    CHECK(mouseButtonName(MouseButton::Right) == "Right mouse");
    CHECK(mouseButtonName(MouseButton::Middle) == "Middle mouse");
    CHECK(mouseButtonName(MouseButton::X1) == "Mouse 4");
    CHECK(mouseButtonName(MouseButton::X2) == "Mouse 5");

    for (const std::string name :
         {"Space", "Left Ctrl", "G", "1", "F12", "Return", "Keypad Enter", "\\", "Left",
          "Left mouse", "Right mouse", "Middle mouse", "Mouse 4", "Mouse 5"}) {
        CAPTURE(name);
        CHECK(inputName(name) == std::optional<std::string>(name));
        CHECK(inputName(lower(name)) == std::optional<std::string>(name));
        CHECK(inputName(upper(name)) == std::optional<std::string>(name));
    }
    for (const std::string text :
         {"", " ", "No such key", "Mouse 3", "Mouse 6", "mouse", "Space "}) {
        CAPTURE(text);
        CHECK_FALSE(inputName(text).has_value());
    }
}

// Criterion A4, and the worry "a mouse button works for fire only". The start has all actions on
// keys, so each of the five mouse buttons is free.
TEST_CASE("binding: each action takes a free key and each mouse button and frees its old key and "
          "survives a save (table: 18 actions and 6 inputs)") {
    KeyBindings start = defaultKeyBindings();
    inputOf(start, Action::Fire) = "K";
    inputOf(start, Action::Zoom) = "L";
    std::vector<std::string> inputs = {"G"};
    for (const MouseButton button : kMouseButtons) {
        inputs.emplace_back(mouseButtonName(button));
    }
    const Folder folder = newFolder("bind");
    const std::filesystem::path path = folder.files / "test.toml";

    for (const ActionRow &row : actionRows()) {
        for (const std::string &input : inputs) {
            CAPTURE(row.name);
            CAPTURE(input);
            Settings settings;
            settings.keys = start;
            KeyBindings expected = start;
            inputOf(expected, row.action) = input;
            REQUIRE_FALSE(boundAction(settings.keys, input).has_value());

            CHECK(bindAction(settings.keys, row.action, lower(input))); // it stores the exact name

            CHECK(text(settings.keys) == text(expected));
            CHECK(boundAction(settings.keys, input) == row.action);
            CHECK_FALSE(boundAction(settings.keys, inputOf(start, row.action)).has_value());

            REQUIRE(saveSettings(utf8(path), settings));
            const Loaded loaded = load(folder, path);
            CHECK(text(loaded.settings.keys) == text(expected));
            CHECK(joined(loaded.warnings) == "");
        }
    }
}

// Criterion A5, and the worries "space and Space count as two keys" and "a refused binding still
// frees the old key".
TEST_CASE(
    "binding: the input of another action and an unknown input are refused and change nothing "
    "(table: each pair of actions)") {
    const KeyBindings start = defaultKeyBindings();

    for (const ActionRow &row : actionRows()) {
        CAPTURE(row.name);
        for (const ActionRow &other : actionRows()) {
            CAPTURE(other.name);
            const bool isOwn = other.action == row.action; // the own input of the action is right
            for (const std::string &input :
                 {other.defaultInput, lower(other.defaultInput), upper(other.defaultInput)}) {
                CAPTURE(input);
                KeyBindings keys = start;
                CHECK(bindAction(keys, row.action, input) == isOwn);
                CHECK(text(keys) == text(start));
            }
        }
        for (const std::string input : {"", "No such key", "Mouse 6"}) {
            CAPTURE(input);
            KeyBindings keys = start;
            CHECK_FALSE(bindAction(keys, row.action, input));
            CHECK(text(keys) == text(start));
        }
    }
}

// Criterion A5, the files. `reset` names the actions that go back to their defaults. Every other
// action has the input of the file, or its default when the file does not name it.
TEST_CASE("duplicates: a file with one input for two actions loads with 18 different inputs in any "
          "order of the lines (table: 13 files)") {
    struct Row {
        std::string name;
        KeyLines keys;
        std::set<std::string> reset;
    };
    const std::vector<Row> rows = {
        {"two actions on a new key", {{"jump", "G"}, {"reload", "G"}}, {"jump", "reload"}},
        {"the same key in another case", {{"jump", "g"}, {"reload", "G"}}, {"jump", "reload"}},
        {"three actions on a new mouse button",
         {{"jump", "Mouse 4"}, {"walk", "Mouse 4"}, {"pause", "Mouse 4"}},
         {"jump", "walk", "pause"}},
        {"the default key of an action that the file does not name", {{"jump", "R"}}, {"jump"}},
        {"the default key of an action that the file names",
         {{"reload", "R"}, {"jump", "R"}},
         {"jump"}},
        {"the key of the scoreboard", {{"skill_control", "Tab"}}, {"skill_control"}},
        // Fire and Jump leave G. Then Reload has the key of Jump, and then Crouch that of Reload.
        {"a chain of three",
         {{"fire", "G"}, {"jump", "G"}, {"reload", "Space"}, {"crouch", "R"}},
         {"fire", "jump", "reload", "crouch"}},
        // Walk and Reload leave Space. Then Jump has the key of Reload.
        {"a swap with a third action on one key",
         {{"jump", "R"}, {"reload", "Space"}, {"walk", "Space"}},
         {"jump", "reload", "walk"}},
        // The swap is right, so the two other actions do not touch it.
        {"two swapped keys beside two actions on a new key",
         {{"jump", "R"}, {"reload", "Space"}, {"walk", "G"}, {"crouch", "G"}},
         {"walk", "crouch"}},
        // Jump has a wrong value and gets Space from its default, where Reload is already.
        {"the key that an action with a wrong value goes back to",
         {{"jump", "No such key"}, {"reload", "Space"}},
         {"jump", "reload"}},
        {"two swapped keys", {{"jump", "R"}, {"reload", "Space"}}, {}},
        {"the swapped mouse buttons", {{"fire", "Right mouse"}, {"zoom", "Left mouse"}}, {}},
        {"three keys in a circle",
         {{"jump", "R"}, {"reload", "Q"}, {"skill_movement", "Space"}},
         {}},
    };
    const Folder folder = newFolder("twice");

    for (const Row &row : rows) {
        CAPTURE(row.name);
        Settings expected;
        expected.sensitivity = 7.25f;
        for (const ActionRow &action : actionRows()) {
            for (const auto &[name, input] : row.keys) {
                if (name == action.name && !row.reset.contains(name)) {
                    inputOf(expected.keys, action.action) = input;
                }
            }
        }

        for (const bool isReversed : {false, true}) {
            CAPTURE(isReversed);
            KeyLines keys = row.keys;
            if (isReversed) {
                std::ranges::reverse(keys);
            }

            const Loaded loaded = loadText(folder, keysText(keys));

            CHECK(text(loaded.settings) == text(expected));
            CHECK(differentInputs(loaded.settings.keys) == actionRows().size());
            CAPTURE(joined(loaded.warnings));
            for (const std::string &name : row.reset) {
                CAPTURE(name);
                CHECK(isNamed(loaded.warnings, "keys." + name));
            }
            CHECK(loaded.warnings.size() == row.reset.size()); // no line for an action that stays
        }
    }
}

// Criterion A5, and the worry "the duplicate rule never ends or depends on the order in the file".
// Each file gives every action an input of a small set, so most files hold long chains.
TEST_CASE(
    "duplicates: random files give 18 different inputs and keep an input that nobody else can "
    "have (300 files of a fixed seed)") {
    std::vector<std::string> pool = {"G", "H", "J", "K", "Mouse 4", "Mouse 5"};
    for (const ActionRow &row : actionRows()) {
        pool.push_back(row.defaultInput);
    }
    const Folder folder = newFolder("random_twice");
    std::mt19937 random(37);
    int kept = 0;
    int reset = 0;

    for (int file = 0; file < 300; ++file) {
        CAPTURE(file);
        KeyLines keys;
        for (const ActionRow &row : actionRows()) {
            keys.emplace_back(row.name, pool[random() % pool.size()]);
        }
        const std::string content = keysText(keys);
        CAPTURE(content);

        const Loaded loaded = loadText(folder, content);
        KeyLines reversed = keys;
        std::ranges::reverse(reversed);
        const Loaded other = loadText(folder, keysText(reversed));

        CHECK(text(loaded.settings) == text(other.settings));
        CHECK(differentInputs(loaded.settings.keys) == actionRows().size());
        for (std::size_t i = 0; i < keys.size(); ++i) {
            const ActionRow &row = actionRows()[i];
            CAPTURE(row.name);
            const std::string &wanted = keys[i].second;
            const std::string &got = inputOf(loaded.settings.keys, row.action);
            if (got == wanted) {
                ++kept;
            } else {
                ++reset;
                CHECK(got == row.defaultInput);
                CHECK(isNamed(loaded.warnings, "keys." + row.name));
            }
            const bool isAlone =
                std::ranges::count(keys, wanted, &KeyLines::value_type::second) == 1;
            const bool isDefaultOfOther =
                std::ranges::any_of(actionRows(), [&](const ActionRow &a) {
                    return a.action != row.action && a.defaultInput == wanted;
                });
            if (isAlone && !isDefaultOfOther) {
                CHECK(got == wanted);
            }
        }
    }
    CHECK(kept > 0);
    CHECK(reset > 0);
}
