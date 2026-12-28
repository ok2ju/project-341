#include "render/file.h"

#include <fstream>
#include <ios>
#include <iterator>

namespace p341 {

std::filesystem::path utf8Path(std::string_view path) {
    return {std::u8string(path.begin(), path.end())};
}

std::optional<std::string> readFile(std::string_view path) {
    std::ifstream file(utf8Path(path), std::ios::binary);
    if (!file.is_open()) {
        return std::nullopt;
    }
    return std::string(std::istreambuf_iterator<char>(file), {});
}

} // namespace p341
