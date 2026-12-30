#pragma once

// Helpers for the tests of T37: a new folder for the files of a test, the log as lines, the actions
// with their names in the file, a settings file as text, and `Settings` as text.
//
// "Rules for the tests" of plan.md: no test uses the settings folder or a display, and no test
// includes the SDL headers.

#include <doctest/doctest.h>

// The new header of plan.md stands first. Until ship step 1 it is the first compiler error of each
// file that includes this one.
#include "app/settings.h"

#include "app/input.h"
#include "app/options.h"
#include "core/log.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace settingsfiles {

// --- Files ---------------------------------------------------------------------------------------

inline std::string utf8(const std::filesystem::path &path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

// The files of one test. `files` starts empty. The log stands beside it, so that a test can count
// what is in `files`.
struct Folder {
    std::filesystem::path files;
    std::filesystem::path log;
};

// `name` must not hold the name of a setting, because a log line can hold the path.
inline Folder newFolder(const std::string &name) {
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / ("p341_T37_" + name);
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root / "files");
    return {.files = root / "files", .log = root / "log.txt"};
}

inline void writeFile(const std::filesystem::path &path, const std::string &bytes) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file << bytes;
    file.close();
    REQUIRE(file.good());
}

inline std::string readFile(const std::filesystem::path &path) {
    std::ifstream file(path, std::ios::binary);
    REQUIRE(file.is_open());
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

inline int entriesIn(const std::filesystem::path &folder) {
    const std::filesystem::directory_iterator entries(folder);
    return static_cast<int>(std::distance(begin(entries), end(entries)));
}

// --- The display and the log ---------------------------------------------------------------------

inline constexpr std::array<p341::ScreenSize, 4> kModes{
    {{2560, 1440}, {1920, 1080}, {1280, 720}, {800, 600}}};

struct Loaded {
    p341::Settings settings;
    std::vector<std::string> warnings; // the [warn] lines of the load
};

inline Loaded load(const Folder &folder, const std::filesystem::path &path,
                   std::span<const p341::ScreenSize> modes = kModes) {
    REQUIRE(p341::logOpenFile(utf8(folder.log)));
    Loaded loaded{.settings = p341::loadSettings(utf8(path), modes), .warnings = {}};
    std::ifstream log(folder.log);
    std::string line;
    while (std::getline(log, line)) {
        if (line.starts_with("[warn] ")) {
            loaded.warnings.push_back(line);
        }
    }
    return loaded;
}

// Writes `text` to a file and loads it.
inline Loaded loadText(const Folder &folder, const std::string &text,
                       std::span<const p341::ScreenSize> modes = kModes) {
    const std::filesystem::path path = folder.files / "test.toml";
    writeFile(path, text);
    return load(folder, path, modes);
}

// True when `line` holds `name` and not only as a part of a longer name.
inline bool holdsName(const std::string &line, std::string_view name) {
    const auto isNameChar = [](char c) {
        return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
    };
    for (std::size_t at = line.find(name); at != std::string::npos; at = line.find(name, at + 1)) {
        const std::size_t end = at + name.size();
        if ((at == 0 || !isNameChar(line[at - 1])) &&
            (end == line.size() || !isNameChar(line[end]))) {
            return true;
        }
    }
    return false;
}

inline bool isNamed(const std::vector<std::string> &warnings, std::string_view name) {
    return std::ranges::any_of(warnings,
                               [name](const std::string &line) { return holdsName(line, name); });
}

inline std::string joined(const std::vector<std::string> &lines) {
    std::string text;
    for (const std::string &line : lines) {
        text += line + "\n";
    }
    return text;
}

// --- The actions ---------------------------------------------------------------------------------

struct ActionRow {
    p341::Action action;
    std::string name;         // in the file, after "keys."
    std::string defaultInput; // PLAN 4
};

// The actions of PLAN 4 with their names of plan.md, "The file".
inline const std::vector<ActionRow> &actionRows() {
    using p341::Action;
    static const std::vector<ActionRow> rows = {
        {Action::MoveForward, "move_forward", "W"},
        {Action::MoveBack, "move_back", "S"},
        {Action::MoveLeft, "move_left", "A"},
        {Action::MoveRight, "move_right", "D"},
        {Action::Jump, "jump", "Space"},
        {Action::Crouch, "crouch", "Left Ctrl"},
        {Action::Walk, "walk", "Left Shift"},
        {Action::Fire, "fire", "Left mouse"},
        {Action::Reload, "reload", "R"},
        {Action::Zoom, "zoom", "Right mouse"},
        {Action::WeaponBase, "weapon_base", "1"},
        {Action::WeaponSignature, "weapon_signature", "2"},
        {Action::SkillMovement, "skill_movement", "Q"},
        {Action::SkillControl, "skill_control", "E"},
        {Action::SkillProtect, "skill_protect", "F"},
        {Action::Scoreboard, "scoreboard", "Tab"},
        {Action::Pause, "pause", "Escape"},
        {Action::DebugOverlay, "debug_overlay", "F1"},
    };
    return rows;
}

inline std::string &inputOf(p341::KeyBindings &keys, p341::Action action) {
    return keys.inputs.at(static_cast<std::size_t>(action));
}

inline const std::string &inputOf(const p341::KeyBindings &keys, p341::Action action) {
    return keys.inputs.at(static_cast<std::size_t>(action));
}

inline std::string text(const p341::KeyBindings &keys) {
    std::string lines;
    for (const ActionRow &row : actionRows()) {
        lines += "keys." + row.name + " = " + inputOf(keys, row.action) + "\n";
    }
    return lines;
}

// --- A settings file -----------------------------------------------------------------------------

// One line of a settings file, and what it changes in `Settings`.
struct Entry {
    std::string name;  // "keys.jump" for the value `jump` of the table `keys`
    std::string value; // as TOML
    std::function<void(p341::Settings &)> apply;
};

// Every setting of PLAN 10 with a value that is not its default. No input is a default of PLAN 4,
// so one action can go back to its default and meet no other.
inline const std::vector<Entry> &changedEntries() {
    using p341::Settings;
    static const std::vector<Entry> entries = [] {
        std::vector<Entry> list = {
            {"sensitivity", "7.25", [](Settings &s) { s.sensitivity = 7.25f; }},
            {"horizontal_fov", "112.5", [](Settings &s) { s.horizontalFov = 112.5f; }},
            {"zoom_mode", "\"toggle\"", [](Settings &s) { s.zoomMode = p341::ZoomMode::Toggle; }},
            {"frame_limit", "144", [](Settings &s) { s.frameLimit = 144; }},
            {"vsync", "true", [](Settings &s) { s.vsync = true; }},
            {"fullscreen", "false", [](Settings &s) { s.fullscreen = false; }},
            {"resolution", "\"1280x720\"",
             [](Settings &s) { s.resolution = p341::ScreenSize{1280, 720}; }},
            {"quality", "\"low\"", [](Settings &s) { s.quality = p341::Quality::Low; }},
            {"master_volume", "35", [](Settings &s) { s.masterVolume = 35; }},
            {"speed_meter", "true", [](Settings &s) { s.speedMeter = true; }},
            {"fps", "true", [](Settings &s) { s.fps = true; }},
            {"team_size", "2", [](Settings &s) { s.teamSize = 2; }},
            {"difficulty", "5", [](Settings &s) { s.difficulty = 5; }},
        };
        // In the order of `actionRows`. `'\'` is a TOML string of one backslash.
        const std::vector<std::string> inputs = {
            "Up",      "Down",         "Left", "Right", "Mouse 4", "C", "Middle mouse",
            "Mouse 5", "Keypad Enter", "Z",    "3",     "4",       "G", "H",
            "J",       "CapsLock",     "P",    "\\"};
        REQUIRE(inputs.size() == actionRows().size());
        for (std::size_t i = 0; i < inputs.size(); ++i) {
            const p341::Action action = actionRows()[i].action;
            const std::string input = inputs[i];
            list.push_back({"keys." + actionRows()[i].name, "'" + input + "'",
                            [action, input](Settings &s) { inputOf(s.keys, action) = input; }});
        }
        return list;
    }();
    return entries;
}

struct Line {
    std::string name;
    std::string value;
};

// The lines as a TOML file, in their order: the plain names first and then the table `keys`.
inline std::string tomlText(const std::vector<Line> &lines) {
    const std::string table = "keys.";
    std::string top;
    std::string keys;
    for (const Line &line : lines) {
        if (line.name.starts_with(table)) {
            keys += line.name.substr(table.size()) + " = " + line.value + "\n";
        } else {
            top += line.name + " = " + line.value + "\n";
        }
    }
    return keys.empty() ? top : top + "\n[keys]\n" + keys;
}

// `changedEntries` as lines.
inline std::vector<Line> changedLines() {
    std::vector<Line> lines;
    for (const Entry &entry : changedEntries()) {
        lines.push_back({entry.name, entry.value});
    }
    return lines;
}

// What `changedEntries` gives, with the default for `except`.
inline p341::Settings changedSettings(std::string_view except = "") {
    p341::Settings settings;
    for (const Entry &entry : changedEntries()) {
        if (entry.name != except) {
            entry.apply(settings);
        }
    }
    return settings;
}

// --- Settings as text ----------------------------------------------------------------------------

// Every field on its own line. A float has the digits that make it exact.
inline std::string text(const p341::Settings &settings) {
    std::ostringstream out;
    out.precision(9);
    out << std::boolalpha;
    out << "sensitivity = " << settings.sensitivity << "\n";
    out << "horizontal_fov = " << settings.horizontalFov << "\n";
    out << "zoom_mode = " << static_cast<int>(settings.zoomMode) << "\n";
    out << "frame_limit = " << settings.frameLimit << "\n";
    out << "vsync = " << settings.vsync << "\n";
    out << "fullscreen = " << settings.fullscreen << "\n";
    if (settings.resolution) {
        out << "resolution = " << settings.resolution->width << "x" << settings.resolution->height
            << "\n";
    } else {
        out << "resolution = desktop\n";
    }
    out << "quality = " << static_cast<int>(settings.quality) << "\n";
    out << "master_volume = " << settings.masterVolume << "\n";
    out << "speed_meter = " << settings.speedMeter << "\n";
    out << "fps = " << settings.fps << "\n";
    out << "team_size = " << settings.teamSize << "\n";
    out << "difficulty = " << settings.difficulty << "\n";
    out << text(settings.keys);
    return out.str();
}

} // namespace settingsfiles
