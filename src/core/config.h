#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <variant>

namespace p341 {

// A TOML file as a flat list of values. Only `core` knows the TOML library (ADR 4).

// A table with nothing in it. It has the name of the table, such as "keys".
struct ConfigEmptyTable {
    bool operator==(const ConfigEmptyTable &) const = default;
};

// monostate: a value of a type that the game does not use, such as an array or a date.
using ConfigValue =
    std::variant<std::monostate, bool, int64_t, double, std::string, ConfigEmptyTable>;
// The value `jump` of the table `keys` has the name "keys.jump".
using ConfigValues = std::map<std::string, ConfigValue>;

enum class ConfigStatus : uint8_t { Ok, Missing, Broken };

struct ConfigFile {
    ConfigStatus status = ConfigStatus::Missing;
    std::string message; // why the file is Broken. Else empty
    ConfigValues values; // empty unless Ok
};

// `path` is UTF-8, as SDL returns it. Broken is also a file that cannot be read.
ConfigFile readConfig(const std::string &path);

// Writes a second file beside `path` and renames it, so a failed write leaves the old file as it
// was. Returns false on a failure. The part of a name before the first dot is its table. A
// monostate and an empty table are left out.
bool writeConfig(const std::string &path, const ConfigValues &values);

} // namespace p341
