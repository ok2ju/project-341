#include <doctest/doctest.h>

#include "app/settings.h"
#include "core/log.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

using namespace p341;

namespace {

// Paths are ASCII here: the acceptance tests of T37 cover the rest.
struct TestFolder {
    std::filesystem::path root;
    std::filesystem::path file;

    // Each test has its own `name`, because ctest can run two tests at the same time.
    explicit TestFolder(const std::string &name)
        : root(std::filesystem::temp_directory_path() / ("p341_config_" + name)),
          file(root / "test.toml") {
        std::filesystem::remove_all(root);
        std::filesystem::create_directories(root);
    }

    // The [warn] lines of a load of `file`.
    std::vector<std::string> warningsOfLoad() const {
        const std::filesystem::path logPath = root / "log.txt";
        REQUIRE(logOpenFile(logPath.string()));
        CHECK(loadSettings(file.string(), {}) == Settings{});
        std::ifstream log(logPath);
        std::vector<std::string> warnings;
        for (std::string line; std::getline(log, line);) {
            if (line.starts_with("[warn] ")) {
                warnings.push_back(line);
            }
        }
        return warnings;
    }

    void write(const std::string &text) const {
        std::ofstream out(file, std::ios::binary | std::ios::trunc);
        out << text;
        out.close();
        REQUIRE(out.good());
    }
};

} // namespace

// T37. A table with nothing in it is a wrong value of a setting too, and `[keys]` may be empty.
TEST_CASE(
    "settings: an empty table gives a warning with its name and an empty keys table gives none") {
    struct Row {
        std::string text;
        std::string name; // in the warning. Empty: no warning
    };
    const std::vector<Row> rows = {
        {"fps = {}\n", "fps"},
        {"[sensitivity]\n", "sensitivity"},
        {"[keys.jump]\n", "keys.jump"},
        {"[video]\n", "video"},
        {"keys = []\n", "keys"},
        {"[keys]\n", ""},
        {"keys = {}\n", ""},
    };
    const TestFolder folder("tables");
    for (const Row &row : rows) {
        CAPTURE(row.text);
        folder.write(row.text);

        const std::vector<std::string> warnings = folder.warningsOfLoad();

        REQUIRE(warnings.size() == (row.name.empty() ? 0U : 1U));
        if (!row.name.empty()) {
            CHECK(warnings[0].find(" " + row.name) != std::string::npos);
        }
    }
}

#ifndef _WIN32 // the permissions of Windows cannot take the right to read a file away
TEST_CASE("settings: a file that cannot be read gives the defaults and one warning with its path") {
    const TestFolder folder("no_read");
    folder.write("fps = true\n");
    std::filesystem::permissions(folder.file, std::filesystem::perms::none);

    const std::vector<std::string> warnings = folder.warningsOfLoad();

    REQUIRE(warnings.size() == 1);
    CHECK(warnings[0].find(folder.file.string()) != std::string::npos);
}
#endif
