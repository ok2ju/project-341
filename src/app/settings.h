#pragma once

#include "app/input.h"
#include "app/loop.h"
#include "app/options.h"
#include "audio/audio.h"
#include "render/camera.h"

#include <optional>
#include <span>
#include <string>

namespace p341 {

// The settings of PLAN 10.

inline constexpr double kMinSensitivity = 0.1;
inline constexpr double kMaxSensitivity = 20.0;
inline constexpr double kMinHorizontalFov = 80.0; // degrees at 16:9
inline constexpr double kMaxHorizontalFov = 130.0;
inline constexpr int kMinFrameLimit = 30; // frames per second. 0 is also right
inline constexpr int kMaxFrameLimit = 1000;

struct Settings {
    float sensitivity = kDefaultSensitivity;
    float horizontalFov = kDefaultHorizontalFov;
    ZoomMode zoomMode = ZoomMode::Hold;
    int frameLimit = kDefaultFrameLimit; // 0: none
    bool vsync = false;
    bool fullscreen = true;
    std::optional<ScreenSize> resolution; // empty: the desktop mode
    Quality quality = Quality::High;
    int masterVolume = kDefaultMasterVolume;
    bool speedMeter = false;
    bool fps = false;
    KeyBindings keys = defaultKeyBindings();
    int teamSize = kDefaultTeamSize;
    int difficulty = kDefaultDifficulty;
    bool operator==(const Settings &) const = default;
};

// The quality of this run: that of `--quality`, or that of the setting when the flag is absent.
Quality activeQuality(const Options &options, const Settings &settings);

// Reads the settings file at `path` (UTF-8) and never writes it. A missing file gives the defaults.
// A broken file gives the defaults and one warning. A wrong value gives the default of its setting
// and one warning with its name. `displayModes` are the sizes that `resolution` may have.
Settings loadSettings(const std::string &path, std::span<const ScreenSize> displayModes);

// Writes every setting. Returns false on a failure, and the old file then stays as it was.
bool saveSettings(const std::string &path, const Settings &settings);

} // namespace p341
