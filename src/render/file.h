#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace p341 {

// The path of a UTF-8 text. A narrow path would be read in the ANSI code page on Windows.
std::filesystem::path utf8Path(std::string_view path);

// The bytes of the file, or nothing when it does not open. `path` is UTF-8.
std::optional<std::string> readFile(std::string_view path);

} // namespace p341
