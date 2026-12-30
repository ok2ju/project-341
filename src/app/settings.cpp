#include "app/settings.h"

#include "bots/gunner.h"
#include "core/config.h"
#include "core/log.h"
#include "sim/limits.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace p341 {

namespace {

constexpr int kMaxVolume = 100;

constexpr std::string_view kDesktop = "desktop"; // the resolution of the desktop mode

// The names in the file. The index is the value of the enum.
constexpr std::string_view kZoomModeNames[] = {"hold", "toggle"};
constexpr std::string_view kQualityNames[] = {"low", "high"};
constexpr std::array<std::string_view, kActionCount> kActionNames{
    "move_forward",   "move_back",     "move_left",     "move_right",
    "jump",           "crouch",        "walk",          "fire",
    "reload",         "zoom",          "weapon_base",   "weapon_signature",
    "skill_movement", "skill_control", "skill_protect", "scoreboard",
    "pause",          "debug_overlay",
};

std::string keyName(std::size_t action) { return "keys." + std::string(kActionNames.at(action)); }

std::string sizeText(ScreenSize size) {
    return std::to_string(size.width) + "x" + std::to_string(size.height);
}

void warnDefault(std::string_view name, std::string_view reason) {
    logWarn("settings: " + std::string(name) + " " + std::string(reason) +
            ", so it has its default");
}

// Takes the values out of a file, one name after the other. Each function leaves `target` at its
// default when the file does not have the name, and also warns when the value is wrong.
class SettingsReader {
  public:
    explicit SettingsReader(ConfigValues fileValues) : values(std::move(fileValues)) {}

    void readDecimal(const std::string &name, double min, double max, float &target) {
        const std::optional<ConfigValue> value = take(name);
        if (!value) {
            return;
        }
        double number = 0.0;
        if (const auto *decimal = std::get_if<double>(&*value)) {
            number = *decimal;
        } else if (const auto *whole = std::get_if<int64_t>(&*value)) {
            number = static_cast<double>(*whole);
        } else {
            warnWrong(name);
            return;
        }
        if (number >= min && number <= max) { // false for nan
            target = static_cast<float>(number);
        } else {
            warnWrong(name);
        }
    }

    // `extra` is one more right value, outside the range.
    void readWhole(const std::string &name, int min, int max, int &target,
                   std::optional<int> extra = std::nullopt) {
        const std::optional<ConfigValue> value = take(name);
        if (!value) {
            return;
        }
        const auto *number = std::get_if<int64_t>(&*value);
        if (number != nullptr && ((*number >= min && *number <= max) || extra == *number)) {
            target = static_cast<int>(*number);
        } else {
            warnWrong(name);
        }
    }

    void readSwitch(const std::string &name, bool &target) {
        const std::optional<ConfigValue> value = take(name);
        if (!value) {
            return;
        }
        if (const auto *isOn = std::get_if<bool>(&*value)) {
            target = *isOn;
        } else {
            warnWrong(name);
        }
    }

    template <typename Enum>
    void readChoice(const std::string &name, std::span<const std::string_view> names,
                    Enum &target) {
        const std::optional<ConfigValue> value = take(name);
        if (!value) {
            return;
        }
        const auto *text = std::get_if<std::string>(&*value);
        const auto place = text != nullptr ? std::ranges::find(names, *text) : names.end();
        if (place != names.end()) {
            target = static_cast<Enum>(place - names.begin());
        } else {
            warnWrong(name);
        }
    }

    void readResolution(const std::string &name, std::span<const ScreenSize> displayModes,
                        std::optional<ScreenSize> &target) {
        const std::optional<ConfigValue> value = take(name);
        if (!value) {
            return;
        }
        const auto *text = std::get_if<std::string>(&*value);
        if (text != nullptr && *text == kDesktop) {
            target = std::nullopt;
            return;
        }
        const auto mode =
            text != nullptr ? std::ranges::find(displayModes, *text, sizeText) : displayModes.end();
        if (mode != displayModes.end()) {
            target = *mode;
        } else {
            warnWrong(name);
        }
    }

    void readInput(const std::string &name, std::string &target) {
        const std::optional<ConfigValue> value = take(name);
        if (!value) {
            return;
        }
        const auto *text = std::get_if<std::string>(&*value);
        if (std::optional<std::string> input = text != nullptr ? inputName(*text) : std::nullopt) {
            target = *std::move(input);
        } else {
            warnWrong(name);
        }
    }

    // Call it last: what is left has no reader.
    void warnUnknownNames() const {
        for (const auto &[name, value] : values) {
            logWarn("settings: the game does not know the name " + name);
        }
    }

  private:
    std::optional<ConfigValue> take(const std::string &name) {
        auto node = values.extract(name);
        if (node.empty()) {
            return std::nullopt;
        }
        return std::move(node.mapped());
    }

    static void warnWrong(std::string_view name) { warnDefault(name, "has a wrong value"); }

    ConfigValues values;
};

// While two actions have one input, each of them that is not on its own default goes back to it.
// All actions of one round go back together, so the order of the file has no effect. It ends,
// because the defaults are all different and an action goes back at most once.
void resetDuplicates(KeyBindings &keys) {
    const KeyBindings defaults = defaultKeyBindings();
    while (true) {
        std::vector<std::size_t> duplicates;
        for (std::size_t action = 0; action < keys.inputs.size(); ++action) {
            const std::string &input = keys.inputs.at(action);
            if (input != defaults.inputs.at(action) && std::ranges::count(keys.inputs, input) > 1) {
                duplicates.push_back(action);
            }
        }
        if (duplicates.empty()) {
            return;
        }
        for (const std::size_t action : duplicates) {
            warnDefault(keyName(action), "has the key of another action");
            keys.inputs.at(action) = defaults.inputs.at(action);
        }
    }
}

// The number with the fewest digits that gives the same float, so that 3.3 is 3.3 in the file.
double shortDecimal(float value) {
    constexpr int kEnoughDigits = 9; // for each float
    constexpr std::size_t kMaxText = 32;
    std::array<char, kMaxText> text{};
    double decimal = 0.0;
    for (int digits = 1; digits <= kEnoughDigits; ++digits) {
        std::snprintf(text.data(), text.size(), "%.*g", digits, static_cast<double>(value));
        decimal = std::strtod(text.data(), nullptr);
        if (static_cast<float>(decimal) == value) {
            break;
        }
    }
    return decimal;
}

} // namespace

Quality activeQuality(const Options &options, const Settings &settings) {
    return options.quality.value_or(settings.quality);
}

Settings loadSettings(const std::string &path, std::span<const ScreenSize> displayModes) {
    ConfigFile file = readConfig(path);
    if (file.status == ConfigStatus::Broken) {
        logWarn("the settings file is broken, so every setting has its default: " + path + ": " +
                file.message);
    }
    if (file.status != ConfigStatus::Ok) {
        return {};
    }

    // `[keys]` with nothing under it is right: each action then has its default.
    const auto keys = file.values.find("keys");
    if (keys != file.values.end() && std::holds_alternative<ConfigEmptyTable>(keys->second)) {
        file.values.erase(keys);
    }

    Settings settings;
    SettingsReader reader(std::move(file.values));
    reader.readDecimal("sensitivity", kMinSensitivity, kMaxSensitivity, settings.sensitivity);
    reader.readDecimal("horizontal_fov", kMinHorizontalFov, kMaxHorizontalFov,
                       settings.horizontalFov);
    reader.readChoice("zoom_mode", kZoomModeNames, settings.zoomMode);
    reader.readWhole("frame_limit", kMinFrameLimit, kMaxFrameLimit, settings.frameLimit, 0);
    reader.readSwitch("vsync", settings.vsync);
    reader.readSwitch("fullscreen", settings.fullscreen);
    reader.readResolution("resolution", displayModes, settings.resolution);
    reader.readChoice("quality", kQualityNames, settings.quality);
    reader.readWhole("master_volume", 0, kMaxVolume, settings.masterVolume);
    reader.readSwitch("speed_meter", settings.speedMeter);
    reader.readSwitch("fps", settings.fps);
    reader.readWhole("team_size", 1, kMaxTeamSize, settings.teamSize);
    reader.readWhole("difficulty", kMinDifficulty, kMaxDifficulty, settings.difficulty);
    for (std::size_t action = 0; action < kActionNames.size(); ++action) {
        reader.readInput(keyName(action), settings.keys.inputs.at(action));
    }
    reader.warnUnknownNames();
    resetDuplicates(settings.keys);
    return settings;
}

bool saveSettings(const std::string &path, const Settings &settings) {
    const std::string resolution =
        settings.resolution ? sizeText(*settings.resolution) : std::string(kDesktop);
    ConfigValues values{
        {"sensitivity", shortDecimal(settings.sensitivity)},
        {"horizontal_fov", shortDecimal(settings.horizontalFov)},
        {"zoom_mode", std::string(kZoomModeNames[static_cast<std::size_t>(settings.zoomMode)])},
        {"frame_limit", int64_t{settings.frameLimit}},
        {"vsync", settings.vsync},
        {"fullscreen", settings.fullscreen},
        {"resolution", resolution},
        {"quality", std::string(kQualityNames[static_cast<std::size_t>(settings.quality)])},
        {"master_volume", int64_t{settings.masterVolume}},
        {"speed_meter", settings.speedMeter},
        {"fps", settings.fps},
        {"team_size", int64_t{settings.teamSize}},
        {"difficulty", int64_t{settings.difficulty}},
    };
    for (std::size_t action = 0; action < kActionNames.size(); ++action) {
        values.emplace(keyName(action), settings.keys.inputs.at(action));
    }
    return writeConfig(path, values);
}

} // namespace p341
