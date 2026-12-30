#include "settings_files.h"

#include "core/config.h"

#include <cstddef>
#include <filesystem>
#include <random>
#include <set>
#include <string>
#include <system_error>
#include <vector>

using namespace p341;
using namespace settingsfiles;

namespace {

// Saves `settings`, loads the file and compares.
void checkRoundTrip(const Folder &folder, const Settings &settings) {
    const std::filesystem::path path = folder.files / "test.toml";
    REQUIRE(saveSettings(utf8(path), settings));

    const Loaded loaded = load(folder, path);

    CHECK(text(loaded.settings) == text(settings));
    CHECK(loaded.settings == settings);
    CHECK(joined(loaded.warnings) == "");
}

#ifndef _WIN32
// A folder that takes no new file. The destructor opens it again, also when a test ends early, so
// that the next run can delete it.
class ClosedFolder {
  public:
    explicit ClosedFolder(const std::filesystem::path &path) : folder(path) {
        using std::filesystem::perms;
        std::filesystem::permissions(folder, perms::owner_read | perms::owner_exec);
    }
    ~ClosedFolder() {
        std::error_code ignored;
        std::filesystem::permissions(folder, std::filesystem::perms::owner_all, ignored);
    }
    ClosedFolder(const ClosedFolder &) = delete;
    ClosedFolder &operator=(const ClosedFolder &) = delete;

  private:
    std::filesystem::path folder;
};
#endif

} // namespace

// Criterion A1.
TEST_CASE("save: the settings come back equal (table: defaults and all changed and the limits and "
          "each display mode)") {
    struct Row {
        std::string name;
        Settings settings;
    };
    Settings low;
    low.sensitivity = static_cast<float>(kMinSensitivity);
    low.horizontalFov = static_cast<float>(kMinHorizontalFov);
    low.frameLimit = kMinFrameLimit;
    low.masterVolume = 0;
    low.teamSize = 1;
    low.difficulty = 1;
    Settings high;
    high.sensitivity = static_cast<float>(kMaxSensitivity);
    high.horizontalFov = static_cast<float>(kMaxHorizontalFov);
    high.frameLimit = kMaxFrameLimit;
    high.masterVolume = 100;
    high.teamSize = 5;
    high.difficulty = 5;
    Settings noFrameLimit;
    noFrameLimit.frameLimit = 0;
    std::vector<Row> rows = {{"defaults", Settings{}},
                             {"all changed", changedSettings()},
                             {"the low limits", low},
                             {"the high limits", high},
                             {"no frame limit", noFrameLimit}};
    for (const ScreenSize mode : kModes) {
        Settings settings;
        settings.resolution = mode;
        rows.push_back({"a display mode", settings});
    }
    const Folder folder = newFolder("round_trip");

    for (const Row &row : rows) {
        CAPTURE(row.name);
        checkRoundTrip(folder, row.settings);
    }
}

// Criterion A1. 3.3 has no exact float.
TEST_CASE("save: a decimal setting comes back as the same float (3.3 and 200 values of a fixed "
          "seed)") {
    const Folder folder = newFolder("floats");
    Settings settings;
    settings.sensitivity = 3.3f;
    settings.horizontalFov = 103.7f;
    checkRoundTrip(folder, settings);

    std::mt19937 random(37);
    const auto between = [&random](double low, double high) { // never a limit itself
        const double share = (static_cast<double>(random()) + 0.5) / 4294967296.0;
        return static_cast<float>(low + (high - low) * (0.001 + 0.998 * share));
    };
    for (int i = 0; i < 200; ++i) {
        settings.sensitivity = between(kMinSensitivity, kMaxSensitivity);
        settings.horizontalFov = between(kMinHorizontalFov, kMaxHorizontalFov);
        checkRoundTrip(folder, settings);
    }
}

// "Exact rules": the file holds each setting, also one with its default, so that a person can edit
// it (night choice 6).
TEST_CASE("save: the file holds all 31 names of plan.md and no other") {
    const Folder folder = newFolder("names");
    const std::filesystem::path path = folder.files / "test.toml";
    REQUIRE(saveSettings(utf8(path), Settings{}));

    const ConfigFile file = readConfig(utf8(path));

    REQUIRE(file.status == ConfigStatus::Ok);
    std::vector<std::string> names;
    for (const auto &[name, value] : file.values) {
        names.push_back(name);
    }
    std::set<std::string> expected;
    for (const Entry &entry : changedEntries()) {
        expected.insert(entry.name);
    }
    CHECK(joined(names) == joined({expected.begin(), expected.end()}));
}

// Criterion R5.
TEST_CASE("save: it replaces an older file and works with a path that is not ASCII and leaves no "
          "second file") {
    const Folder folder = newFolder("replace");
    // "настройки" and "ü", written as code points so that the encoding of this file does not count.
    const std::filesystem::path sub =
        folder.files / u8"\u043d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438";
    std::filesystem::create_directory(sub);

    for (const std::filesystem::path &path :
         {folder.files / "test.toml", sub / u8"\u00fc \u65e5.toml"}) {
        CAPTURE(utf8(path));
        const int before = entriesIn(path.parent_path());
        writeFile(path, "vsync = true\n" + std::string(100000, '#')); // longer than the new one

        REQUIRE(saveSettings(utf8(path), changedSettings()));
        CHECK(text(load(folder, path).settings) == text(changedSettings()));
        REQUIRE(saveSettings(utf8(path), Settings{}));
        CHECK(text(load(folder, path).settings) == text(Settings{}));

        CHECK(readFile(path).size() < 100000U);
        CHECK(entriesIn(path.parent_path()) == before + 1);
    }
}

// Criterion R5, and the worry "a failed save destroys the old file or leaves a second file".
TEST_CASE("save: a failed save gives false and keeps what was there and leaves no second file") {
    const Folder folder = newFolder("failed_save");

    // The folder does not exist.
    CHECK_FALSE(saveSettings(utf8(folder.files / "missing" / "test.toml"), Settings{}));
    CHECK(entriesIn(folder.files) == 0);

    // The target is a folder with a file in it. The second file can be written, the rename fails.
    const std::filesystem::path taken = folder.files / "taken.toml";
    std::filesystem::create_directory(taken);
    writeFile(taken / "old.txt", "old");
    CHECK_FALSE(saveSettings(utf8(taken), Settings{}));
    CHECK(entriesIn(folder.files) == 1);
    CHECK(entriesIn(taken) == 1);
    CHECK(readFile(taken / "old.txt") == "old");

#ifndef _WIN32 // Windows has no folder that refuses a new file through its permissions alone
    // The folder takes no new file, but the old file itself can be written.
    const std::filesystem::path closed = folder.files / "closed";
    std::filesystem::create_directory(closed);
    writeFile(closed / "test.toml", "vsync = true\n");
    bool saved = false;
    {
        const ClosedFolder guard(closed);
        saved = saveSettings(utf8(closed / "test.toml"), Settings{});
    }
    CHECK_FALSE(saved);
    CHECK(readFile(closed / "test.toml") == "vsync = true\n");
    CHECK(entriesIn(closed) == 1);
#endif
}
