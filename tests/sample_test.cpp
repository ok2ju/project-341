#include <doctest/doctest.h>

#include "core/log.h"

#include <filesystem>
#include <fstream>
#include <string>

TEST_CASE("sample: a log line reaches the file") {
    // The name is not ASCII. If logOpenFile read the path in the ANSI code page of Windows, it
    // would write a file with another name, and the read below would fail.
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / u8"p341_sample_log_\u00f6.txt";
    const std::u8string utf8Path = path.u8string();
    REQUIRE(p341::logOpenFile(std::string(utf8Path.begin(), utf8Path.end())));
    p341::logInfo("sample line");

    std::ifstream file(path);
    std::string line;
    REQUIRE(std::getline(file, line));
    CHECK(line == "[info] sample line");
}

namespace {

// A UTF-8 name, as logOpenFile expects it.
std::string utf8Name(const std::filesystem::path &path) {
    const std::u8string name = path.u8string();
    return {name.begin(), name.end()};
}

std::string firstLine(const std::filesystem::path &path) {
    std::ifstream file(path);
    std::string line;
    std::getline(file, line);
    return line;
}

} // namespace

TEST_CASE("sample: logOpenFileKeepPrevious moves the old log to the previous file") {
    const std::filesystem::path folder = std::filesystem::temp_directory_path();
    const std::filesystem::path path = folder / "p341_sample_rotate.log";
    const std::filesystem::path previous = folder / "p341_sample_rotate.previous.log";
    std::filesystem::remove_all(previous);
    REQUIRE(p341::logOpenFile(utf8Name(path)));
    p341::logInfo("old line");

    REQUIRE(p341::logOpenFileKeepPrevious(utf8Name(path), utf8Name(previous)));
    p341::logInfo("new line");

    CHECK(firstLine(previous) == "[info] old line");
    CHECK(firstLine(path) == "[info] new line");
}

TEST_CASE("sample: logOpenFileKeepPrevious keeps the old lines when the rename fails") {
    const std::filesystem::path folder = std::filesystem::temp_directory_path();
    const std::filesystem::path path = folder / "p341_sample_kept.log";
    const std::filesystem::path previous = folder / "p341_sample_kept.previous.log";
    // A folder with the name of the previous log: a file cannot be renamed to it.
    std::filesystem::remove_all(previous);
    REQUIRE(std::filesystem::create_directory(previous));
    REQUIRE(p341::logOpenFile(utf8Name(path)));
    p341::logInfo("old line");

    REQUIRE(p341::logOpenFileKeepPrevious(utf8Name(path), utf8Name(previous)));
    p341::logInfo("new line");

    std::ifstream file(path);
    std::string first;
    std::string warning;
    std::string third;
    REQUIRE(std::getline(file, first));
    REQUIRE(std::getline(file, warning));
    REQUIRE(std::getline(file, third));
    CHECK(first == "[info] old line");
    CHECK(warning.starts_with("[warn] the log of the run before was not renamed"));
    CHECK(third == "[info] new line");
    std::filesystem::remove_all(previous);
}

TEST_CASE("sample: the asset folder exists") {
    CHECK(std::filesystem::is_directory(P341_ASSET_DIR));
}

// The doctest suite of a case is its ctest label. The `debug` preset skips the label `slow`, and
// only the `timing` preset runs the label `timing`.
TEST_CASE("sample: a slow case" * doctest::test_suite("slow")) { CHECK(true); }

TEST_CASE("sample: a timing case" * doctest::test_suite("timing")) { CHECK(true); }
