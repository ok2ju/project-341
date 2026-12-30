#include "core/config.h"

#include <toml++/toml.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>

namespace p341 {

namespace {

// A narrow path would be read in the ANSI code page on Windows, so it goes through char8_t.
std::filesystem::path pathOf(const std::string &utf8) {
    return {std::u8string(utf8.begin(), utf8.end())};
}

ConfigFile broken(std::string message) {
    return {.status = ConfigStatus::Broken, .message = std::move(message), .values = {}};
}

ConfigValue valueOf(const toml::node &node) {
    if (const auto *value = node.as_boolean()) {
        return value->get();
    }
    if (const auto *value = node.as_integer()) {
        return value->get();
    }
    if (const auto *value = node.as_floating_point()) {
        return value->get();
    }
    if (const auto *value = node.as_string()) {
        return value->get();
    }
    return std::monostate{};
}

// A table inside a table is a value that the game does not use.
ConfigValues valuesOf(const toml::table &file) {
    ConfigValues values;
    for (const auto &[key, node] : file) {
        const std::string name(key.str());
        const toml::table *table = node.as_table();
        if (table == nullptr) {
            values.insert_or_assign(name, valueOf(node));
            continue;
        }
        if (table->empty()) {
            values.insert_or_assign(name, ConfigEmptyTable{});
        }
        for (const auto &[innerKey, innerNode] : *table) {
            values.insert_or_assign(name + "." + std::string(innerKey.str()), valueOf(innerNode));
        }
    }
    return values;
}

// The whole file. Empty when it cannot be read. The iterators do not report a failed read, so the
// size of the file shows it.
std::optional<std::string> readBytes(const std::filesystem::path &path) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        return std::nullopt;
    }
    std::string bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    std::error_code error;
    if (std::filesystem::file_size(path, error) != bytes.size() || error) {
        return std::nullopt;
    }
    return bytes;
}

void insertValue(toml::table &table, std::string_view key, const ConfigValue &value) {
    std::visit(
        [&](const auto &content) {
            using Content = std::decay_t<decltype(content)>;
            if constexpr (!std::is_same_v<Content, std::monostate> &&
                          !std::is_same_v<Content, ConfigEmptyTable>) {
                table.insert_or_assign(key, content);
            }
        },
        value);
}

toml::table tableOf(const ConfigValues &values) {
    toml::table file;
    for (const auto &[name, value] : values) {
        const std::string_view text = name;
        const std::size_t dot = text.find('.');
        if (dot == std::string_view::npos) {
            insertValue(file, text, value);
            continue;
        }
        const auto place = file.insert(text.substr(0, dot), toml::table{}).first;
        if (toml::table *table = place->second.as_table()) {
            insertValue(*table, text.substr(dot + 1), value);
        }
    }
    return file;
}

} // namespace

ConfigFile readConfig(const std::string &path) {
    const std::filesystem::path file = pathOf(path);
    std::error_code error;
    const std::filesystem::file_status status = std::filesystem::status(file, error);
    if (status.type() == std::filesystem::file_type::not_found) {
        return {};
    }
    if (!std::filesystem::is_regular_file(status)) {
        return broken(error ? error.message() : "it is not a file");
    }
    const std::optional<std::string> bytes = readBytes(file);
    if (!bytes) {
        return broken("it cannot be read");
    }
    try {
        return {.status = ConfigStatus::Ok, .message = {}, .values = valuesOf(toml::parse(*bytes))};
    } catch (const toml::parse_error &parseError) {
        return broken("line " + std::to_string(parseError.source().begin.line) + ": " +
                      std::string(parseError.description()));
    }
}

bool writeConfig(const std::string &path, const ConfigValues &values) {
    const std::filesystem::path target = pathOf(path);
    const std::filesystem::path second = pathOf(path + ".tmp");
    std::ofstream file(second, std::ios::binary | std::ios::trunc);
    if (!file.is_open()) {
        return false;
    }
    file << tableOf(values) << '\n';
    file.close(); // also writes the rest, so a full disk shows here
    std::error_code error;
    if (file.good()) {
        std::filesystem::rename(second, target, error);
        if (!error) {
            return true;
        }
    }
    std::filesystem::remove(second, error);
    return false;
}

} // namespace p341
