#include "settings_files.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <random>
#include <set>
#include <span>
#include <string>
#include <vector>

using namespace p341;
using namespace settingsfiles;

// Criterion R1. The numbers and the names are those of PLAN 10 and 4, so they are written out here.
TEST_CASE("defaults: the settings are those of PLAN 10 and the 18 inputs are those of PLAN 4") {
    const Settings settings;

    CHECK(settings.sensitivity == 3.0f);
    CHECK(settings.horizontalFov == 100.0f);
    CHECK(settings.zoomMode == ZoomMode::Hold);
    CHECK(settings.frameLimit == 250);
    CHECK_FALSE(settings.vsync);
    CHECK(settings.fullscreen);
    CHECK_FALSE(settings.resolution.has_value());
    CHECK(settings.quality == Quality::High);
    CHECK(settings.masterVolume == 80);
    CHECK_FALSE(settings.speedMeter);
    CHECK_FALSE(settings.fps);
    CHECK(settings.teamSize == 5);
    CHECK(settings.difficulty == 3);

    REQUIRE(actionRows().size() == static_cast<std::size_t>(kActionCount));
    CHECK(settings.keys == defaultKeyBindings());
    std::set<std::string> inputs;
    for (const ActionRow &row : actionRows()) {
        CAPTURE(row.name);
        CHECK(inputOf(settings.keys, row.action) == row.defaultInput);
        CHECK(boundAction(settings.keys, row.defaultInput) == row.action);
        inputs.insert(inputOf(settings.keys, row.action));
    }
    CHECK(inputs.size() == actionRows().size());

    // "Exact rules": these two give the default of a `UserCmd` action only, as before T37. T02 has
    // the keys and the two buttons that give an action.
    for (const std::string key : {"Tab", "Escape", "F1"}) {
        CAPTURE(key);
        CHECK_FALSE(actionForKey(key).has_value());
    }
    for (const MouseButton button : {MouseButton::Middle, MouseButton::X1, MouseButton::X2}) {
        CAPTURE(mouseButtonName(button));
        CHECK_FALSE(actionForMouseButton(button).has_value());
    }
}

// Criterion R2, and the worry "a new setting is saved but not loaded".
TEST_CASE("load: each name sets its own setting and a missing name gives the default with no "
          "warning (table: all 31 names)") {
    const Folder folder = newFolder("one_name");
    REQUIRE(changedEntries().size() == 31U);

    for (const Entry &entry : changedEntries()) {
        CAPTURE(entry.name);
        Settings expected;
        entry.apply(expected);
        REQUIRE(text(expected) != text(Settings{}));

        const Loaded loaded = loadText(folder, tomlText({{entry.name, entry.value}}));

        CHECK(text(loaded.settings) == text(expected));
        CHECK(joined(loaded.warnings) == "");
    }

    const Loaded all = loadText(folder, tomlText(changedLines()));
    CHECK(text(all.settings) == text(changedSettings()));
    CHECK(joined(all.warnings) == "");
}

// Criterion R2. An empty file is part of A3.
TEST_CASE("load: a missing file and an empty file give the defaults with no warning and no file is "
          "created") {
    const Folder folder = newFolder("no_values");

    const Loaded missing = load(folder, folder.files / "missing.toml");
    CHECK(text(missing.settings) == text(Settings{}));
    CHECK(joined(missing.warnings) == "");
    CHECK(entriesIn(folder.files) == 0);

    const Loaded noFolder = load(folder, folder.files / "missing" / "missing.toml");
    CHECK(text(noFolder.settings) == text(Settings{}));
    CHECK(joined(noFolder.warnings) == "");
    CHECK(entriesIn(folder.files) == 0);

    for (const std::string &content : {std::string(), std::string("# only a comment\n")}) {
        CAPTURE(content);
        const Loaded empty = loadText(folder, content);
        CHECK(text(empty.settings) == text(Settings{}));
        CHECK(joined(empty.warnings) == "");
        CHECK(readFile(folder.files / "test.toml") == content);
    }
}

// Criterion R2.
TEST_CASE("load: an unknown name gives one warning with the name and the rest loads (table: 3 "
          "names)") {
    const Folder folder = newFolder("unknown_name");

    for (const Line &unknown : std::vector<Line>{
             {"mouse_smoothing", "2"}, {"video.gamma", "1.5"}, {"keys.fly", "\"T\""}}) {
        CAPTURE(unknown.name);
        std::vector<Line> lines = changedLines();
        lines.insert(lines.begin(), unknown);

        const Loaded loaded = loadText(folder, tomlText(lines));

        CHECK(text(loaded.settings) == text(changedSettings()));
        CAPTURE(joined(loaded.warnings));
        CHECK(loaded.warnings.size() == 1U);
        CHECK(isNamed(loaded.warnings, unknown.name));
    }
}

// Criterion A2. Every other setting of the file is not at its default, so a reset of the whole file
// shows. A number over 32 bits is 2^32 plus a value inside the range that is not the default, so
// a value that wraps shows too.
TEST_CASE("load: a wrong value gives the default of its setting and one warning with its name and "
          "keeps the others (table: each setting)") {
    std::vector<Line> rows = {
        {"sensitivity", "0.0999"},
        {"sensitivity", "20.001"},
        {"sensitivity", "0"},
        {"sensitivity", "-3.0"},
        {"sensitivity", "1e300"},
        {"sensitivity", "nan"},
        {"sensitivity", "-nan"},
        {"sensitivity", "inf"},
        {"sensitivity", "-inf"},
        {"sensitivity", "\"5.0\""},
        {"sensitivity", "true"},
        {"sensitivity", "[5.0]"},
        {"horizontal_fov", "79.99"},
        {"horizontal_fov", "130.01"},
        {"horizontal_fov", "79"},
        {"horizontal_fov", "131"},
        {"horizontal_fov", "nan"},
        {"horizontal_fov", "inf"},
        {"horizontal_fov", "-inf"},
        {"horizontal_fov", "\"90\""},
        {"horizontal_fov", "1979-05-27"},
        {"zoom_mode", "\"press\""},
        {"zoom_mode", "\"\""},
        {"zoom_mode", "1"},
        {"zoom_mode", "true"},
        {"frame_limit", "29"},
        {"frame_limit", "1"},
        {"frame_limit", "-1"},
        {"frame_limit", "1001"},
        {"frame_limit", "4294967296"}, // 2^32 + 0
        {"frame_limit", "4294967396"}, // 2^32 + 100
        {"frame_limit", "9223372036854775807"},
        {"frame_limit", "120.0"},
        {"frame_limit", "\"120\""},
        {"frame_limit", "false"},
        {"frame_limit", "[120]"},
        {"vsync", "1"},
        {"vsync", "\"true\""},
        {"fullscreen", "0"},
        {"fullscreen", "\"false\""},
        {"resolution", "\"1366x768\""}, // a size of another display
        {"resolution", "\"1080x1920\""},
        {"resolution", "1920"},
        {"resolution", "true"},
        {"quality", "\"medium\""},
        {"quality", "\"\""},
        {"quality", "0"},
        {"master_volume", "-1"},
        {"master_volume", "101"},
        {"master_volume", "4294967346"}, // 2^32 + 50
        {"master_volume", "50.0"},
        {"master_volume", "\"50\""},
        {"speed_meter", "1"},
        {"speed_meter", "\"on\""},
        {"fps", "1"},
        {"fps", "\"on\""},
        {"team_size", "0"},
        {"team_size", "6"},
        {"team_size", "4294967299"}, // 2^32 + 3
        {"team_size", "3.0"},
        {"team_size", "\"3\""},
        {"difficulty", "0"},
        {"difficulty", "6"},
        {"difficulty", "4294967300"}, // 2^32 + 4
        {"difficulty", "4.0"},
        {"difficulty", "\"4\""},
        {"keys.jump", "\"\""},
        {"keys.jump", "\"Mouse 6\""},
        {"keys.jump", "44"},
        {"keys.jump", "true"},
        {"keys.jump", "[\"T\"]"},
    };
    for (const ActionRow &action : actionRows()) {
        rows.push_back({"keys." + action.name, "\"No such key\""});
    }
    const Folder folder = newFolder("wrong_value");

    std::set<std::string> covered;
    for (const Line &row : rows) {
        CAPTURE(row.name);
        CAPTURE(row.value);
        std::vector<Line> lines = changedLines();
        for (Line &line : lines) {
            if (line.name == row.name) {
                line.value = row.value;
                covered.insert(line.name);
            }
        }

        const Loaded loaded = loadText(folder, tomlText(lines));

        CHECK(text(loaded.settings) == text(changedSettings(row.name)));
        CAPTURE(joined(loaded.warnings));
        CHECK(loaded.warnings.size() == 1U);
        CHECK(isNamed(loaded.warnings, row.name));
    }
    CHECK(covered.size() == changedEntries().size());
}

// Criterion R3. The limits are the requirement, so they are written out here.
TEST_CASE("load: the limits of each range are right and a whole number is right for a decimal "
          "setting (table: 18 values)") {
    struct Row {
        std::string name;
        std::string value;
        std::function<void(Settings &)> apply;
    };
    const std::vector<Row> rows = {
        {"sensitivity", "0.1", [](Settings &s) { s.sensitivity = 0.1f; }},
        {"sensitivity", "20.0", [](Settings &s) { s.sensitivity = 20.0f; }},
        {"sensitivity", "20", [](Settings &s) { s.sensitivity = 20.0f; }},
        {"sensitivity", "3", [](Settings &s) { s.sensitivity = 3.0f; }},
        {"sensitivity", "4", [](Settings &s) { s.sensitivity = 4.0f; }},
        {"horizontal_fov", "80.0", [](Settings &s) { s.horizontalFov = 80.0f; }},
        {"horizontal_fov", "130.0", [](Settings &s) { s.horizontalFov = 130.0f; }},
        {"horizontal_fov", "80", [](Settings &s) { s.horizontalFov = 80.0f; }},
        {"horizontal_fov", "130", [](Settings &s) { s.horizontalFov = 130.0f; }},
        {"frame_limit", "30", [](Settings &s) { s.frameLimit = 30; }},
        {"frame_limit", "1000", [](Settings &s) { s.frameLimit = 1000; }},
        {"frame_limit", "0", [](Settings &s) { s.frameLimit = 0; }},
        {"master_volume", "0", [](Settings &s) { s.masterVolume = 0; }},
        {"master_volume", "100", [](Settings &s) { s.masterVolume = 100; }},
        {"team_size", "1", [](Settings &s) { s.teamSize = 1; }},
        {"team_size", "5", [](Settings &s) { s.teamSize = 5; }},
        {"difficulty", "1", [](Settings &s) { s.difficulty = 1; }},
        {"difficulty", "5", [](Settings &s) { s.difficulty = 5; }},
    };
    const Folder folder = newFolder("limits");

    for (const Row &row : rows) {
        CAPTURE(row.name);
        CAPTURE(row.value);
        Settings expected;
        row.apply(expected);

        const Loaded loaded = loadText(folder, tomlText({{row.name, row.value}}));

        CHECK(text(loaded.settings) == text(expected));
        CHECK(joined(loaded.warnings) == "");
    }
}

// Criterion R4 (decision 144: the list of display modes is an argument).
TEST_CASE("load: the resolution is the desktop or a size of the given list (table: 15 texts)") {
    struct Row {
        std::string value;
        std::vector<ScreenSize> modes;
        std::optional<ScreenSize> expected;
        bool isRight;
    };
    const std::vector<ScreenSize> modes(kModes.begin(), kModes.end());
    const std::vector<Row> rows = {
        {"2560x1440", modes, ScreenSize{2560, 1440}, true},
        {"800x600", modes, ScreenSize{800, 600}, true},
        {"desktop", modes, std::nullopt, true},
        {"desktop", {}, std::nullopt, true},
        {"1920x1080", {}, std::nullopt, false},
        {"1920x1080", {{1280, 720}}, std::nullopt, false},
        {"1920x720", modes, std::nullopt, false}, // the width of one mode, the height of another
        {"0x0", modes, std::nullopt, false},
        {"-1920x-1080", modes, std::nullopt, false},
        {"4294969216x4294968376", modes, std::nullopt, false}, // 1920x1080 plus 2^32 each
        {"1920", modes, std::nullopt, false},
        {"1920x", modes, std::nullopt, false},
        {"1920x1080x2", modes, std::nullopt, false},
        {"large", modes, std::nullopt, false},
        {"", modes, std::nullopt, false},
    };
    const Folder folder = newFolder("screen_size");

    for (const Row &row : rows) {
        CAPTURE(row.value);
        CAPTURE(row.modes.size());
        Settings expected;
        expected.resolution = row.expected;
        expected.sensitivity = 7.25f;

        const Loaded loaded =
            loadText(folder, "sensitivity = 7.25\nresolution = \"" + row.value + "\"\n", row.modes);

        CHECK(text(loaded.settings) == text(expected));
        CAPTURE(joined(loaded.warnings));
        CHECK(loaded.warnings.size() == (row.isRight ? 0U : 1U));
        CHECK(isNamed(loaded.warnings, "resolution") == !row.isRight);
    }
}

// Criterion A3.
TEST_CASE("load: a broken file gives the defaults and one warning with its path and stays as it "
          "was (table: 6 files and a folder)") {
    const std::string good = tomlText(changedLines());
    std::string noise;
    std::mt19937 random(37); // the same bytes on each system: mt19937 is fixed by the standard
    for (int i = 0; i < 4096; ++i) {
        noise += static_cast<char>(static_cast<unsigned char>(random() & 0xFFU));
    }
    struct Row {
        std::string name;
        std::string content;
    };
    const std::vector<Row> rows = {
        {"syntax_after_good_values.toml", good + "walk = = 3\n"},
        {"open_string.toml", "vsync = true\nquality = \"low"},
        {"noise.toml", noise},
        {"zero_bytes.toml", std::string(64, '\0')},
        {"name_twice.toml", "vsync = true\nfps = true\nvsync = true\n"},
        {"number_over_64_bits.toml", "vsync = true\nframe_limit = 99999999999999999999\n"},
    };
    const Folder folder = newFolder("broken");
    const auto checkDefaults = [&folder](const std::filesystem::path &path) {
        const Loaded loaded = load(folder, path);
        CHECK(text(loaded.settings) == text(Settings{}));
        CAPTURE(joined(loaded.warnings));
        REQUIRE(loaded.warnings.size() == 1U);
        CHECK(loaded.warnings[0].find(utf8(path)) != std::string::npos);
    };

    for (const Row &row : rows) {
        CAPTURE(row.name);
        const std::filesystem::path path = folder.files / row.name;
        writeFile(path, row.content);

        checkDefaults(path);

        CHECK((readFile(path) == row.content));
    }
    CHECK(entriesIn(folder.files) == static_cast<int>(rows.size()));

    const std::filesystem::path path = folder.files / "a_folder.toml";
    std::filesystem::create_directory(path);
    checkDefaults(path);
    CHECK(std::filesystem::is_directory(path));
}
