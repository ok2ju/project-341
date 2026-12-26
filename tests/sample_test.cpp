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

TEST_CASE("sample: the asset folder exists") {
    CHECK(std::filesystem::is_directory(P341_ASSET_DIR));
}

// The doctest suite of a case is its ctest label. The `debug` preset skips the label `slow`, and
// only the `timing` preset runs the label `timing`.
TEST_CASE("sample: a slow case" * doctest::test_suite("slow")) { CHECK(true); }

TEST_CASE("sample: a timing case" * doctest::test_suite("timing")) { CHECK(true); }
