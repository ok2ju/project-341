#include "app/app.h"

#include "app/benchmark.h"
#include "app/headless.h"
#include "app/input.h"
#include "app/loop.h"
#include "app/match.h"
#include "app/menu.h"
#include "app/nav_lines.h"
#include "app/options.h"
#include "app/settings.h"
#include "app/spectator.h"
#include "app/zoom.h"
#include "audio/audio.h"
#include "core/config.h"
#include "core/crash.h"
#include "core/log.h"
#include "core/names.h"
#include "render/camera.h"
#include "render/debug_lines.h"
#include "render/file.h"
#include "render/gl.h"
#include "render/lighting.h"
#include "render/renderer.h"
#include "render/screenshot.h"
#include "sim/limits.h"
#include "sim/view.h"
#include "ui/debug_overlay.h"
#include "ui/hud.h"
#include "ui/menu_screen.h"

#include <SDL3/SDL.h>
#include <glm/glm.hpp>
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl3.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace p341 {

namespace {

// The window with the resolution "desktop". A window of the desktop size does not fit under its own
// title bar.
constexpr ScreenSize kDefaultWindowSize{.width = 1280, .height = 720};

constexpr const char *kSettingsFile = "settings.toml";

constexpr int kDepthBits = 24; // 16 bits make far walls flicker

constexpr glm::vec3 kPlayerLineColor{1.0f, 1.0f, 0.0f};

constexpr int kHumanSlot = 0; // of a match with a human (`Match`)

constexpr double kNanosecondsPerMillisecond = 1e6;

// A benchmark of the default length has room for every sample before its first frame, so no frame
// pays for more room. No machine draws the match at this rate.
constexpr int64_t kBenchmarkMaxFrameRate = 8000; // frames per second

using WindowPtr = std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)>;
using ContextPtr = std::unique_ptr<SDL_GLContextState, decltype(&SDL_GL_DestroyContext)>;

// What the player does with the window. handleEvent and updateCapture change it.
struct PlayerInput {
    InputState actions;
    ViewAngles view{};
    float sensitivity = kDefaultSensitivity; // of the mouse, lower while the human is zoomed
    bool overlayOpen = false;
    bool speedMeterOn = false; // from the settings. The overlay switches it for this run
    bool fpsOn = false;
    bool navLinesOn = false;    // the overlay switches it and shows the lines while it is open
    bool captured = false;      // the mouse is in relative mode
    bool captureFailed = false; // the last change of `captured` failed and is logged
    bool quit = false;
};

std::string_view inputOf(const KeyBindings &keys, Action action) {
    return keys.inputs.at(static_cast<std::size_t>(action));
}

int64_t nowNs() { return static_cast<int64_t>(SDL_GetTicksNS()); }

double toMilliseconds(int64_t ns) { return static_cast<double>(ns) / kNanosecondsPerMillisecond; }

// The folder of the settings file and of the log file (ADR 12), in UTF-8 with a separator at the
// end. Empty when the system has none.
std::optional<std::string> findSettingsDir() {
    char *prefPath = SDL_GetPrefPath(kSettingsOrg, kSettingsApp);
    if (prefPath == nullptr) {
        logWarn(std::string("no settings folder, so no settings file and no log file: ") +
                SDL_GetError());
        return std::nullopt;
    }
    std::string folder = prefPath;
    SDL_free(prefPath);
    return folder;
}

// Opens the log file in the settings folder and makes a crash write its block there. With no
// settings folder, the log lines and the block go to stderr only.
void openLogFile(const std::optional<std::string> &settingsDir) {
    if (!settingsDir) {
        installCrashHandler("");
        return;
    }
    const std::string logPath = *settingsDir + kExecutableName + ".log";
    // Keeps the log of the run before: it can hold the crash block that the player is to send
    // (decision 652). The paths are UTF-8, as in logOpenFile. The first run has no old log, so
    // the error is not reported.
    const auto utf8Path = [](const std::string &path) {
        return std::filesystem::path(std::u8string(path.begin(), path.end()));
    };
    std::error_code noOldLog;
    std::filesystem::rename(utf8Path(logPath),
                            utf8Path(*settingsDir + kExecutableName + ".previous.log"), noOldLog);
    if (!logOpenFile(logPath)) {
        logWarn("the log file does not open: " + logPath);
        installCrashHandler("");
        return;
    }
    installCrashHandler(logPath);
}

// A startup failure is logged, shown in a message box and ends the program (ADR 12). Returns the
// exit code.
int startupFailure(const std::string &message) {
    logError(message);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, kDisplayName, message.c_str(), nullptr);
    return 1;
}

// The folder `assets` next to the executable (UTF-8). Empty when SDL does not know the executable.
std::optional<std::string> findAssetDir() {
    const char *basePath = SDL_GetBasePath(); // ends with a separator
    if (basePath == nullptr) {
        return std::nullopt;
    }
    return std::string(basePath) + "assets";
}

// The message of a findAssetDir that just failed.
std::string noAssetDir() { return std::string("no folder of the executable: ") + SDL_GetError(); }

// The sizes of the fullscreen modes of the main display. A size with several refresh rates is there
// more than once.
std::vector<ScreenSize> displaySizes() {
    int count = 0;
    SDL_DisplayMode **modes = SDL_GetFullscreenDisplayModes(SDL_GetPrimaryDisplay(), &count);
    if (modes == nullptr) {
        logWarn(std::string("no list of display modes: ") + SDL_GetError());
        return {};
    }
    std::vector<ScreenSize> sizes;
    for (const SDL_DisplayMode *mode : std::span(modes, static_cast<std::size_t>(count))) {
        sizes.push_back({.width = mode->w, .height = mode->h});
    }
    SDL_free(static_cast<void *>(modes));
    return sizes;
}

// Reads the settings file. When there is none, writes one with the defaults, for the player to
// edit. `modes` are the sizes that the resolution may have.
Settings readSettings(const std::string &path, std::span<const ScreenSize> modes) {
    const Settings settings = loadSettings(path, modes);
    if (readConfig(path).status == ConfigStatus::Missing && !saveSettings(path, settings)) {
        logWarn("the settings file cannot be written: " + path);
    }
    return settings;
}

void setVsync(bool isOn) {
    if (!SDL_GL_SetSwapInterval(isOn ? 1 : 0)) {
        // A driver may force vsync or refuse it. The game still runs.
        logWarn(std::string("vsync does not change: ") + SDL_GetError());
    }
}

void setFullscreen(SDL_Window *window, bool isOn) {
    if (!SDL_SetWindowFullscreen(window, isOn)) {
        logWarn(std::string("fullscreen does not change: ") + SDL_GetError());
    }
}

void toggleFullscreen(SDL_Window *window) {
    setFullscreen(window, (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) == 0);
}

// Gives the window the resolution and the fullscreen mode of the settings, at the start and after
// a change in the menu. The resolution counts for each time the window is in fullscreen, now or
// after Alt+Enter. Without one, fullscreen keeps the desktop mode and the window has its default
// size.
void setWindowMode(SDL_Window *window, const Settings &settings) {
    SDL_DisplayMode mode{};
    const SDL_DisplayMode *wanted = nullptr; // null: the desktop mode
    if (settings.resolution) {
        if (SDL_GetClosestFullscreenDisplayMode(SDL_GetPrimaryDisplay(), settings.resolution->width,
                                                settings.resolution->height, 0.0f, true, &mode)) {
            wanted = &mode;
        } else {
            logWarn(std::string("no display mode for the resolution: ") + SDL_GetError());
        }
    }
    if (!SDL_SetWindowFullscreenMode(window, wanted)) {
        logWarn(std::string("the resolution does not change: ") + SDL_GetError());
    }
    setFullscreen(window, settings.fullscreen);
    if (!settings.fullscreen) {
        const ScreenSize size = settings.resolution.value_or(kDefaultWindowSize);
        if (!SDL_SetWindowSize(window, size.width, size.height)) {
            logWarn(std::string("the window size does not change: ") + SDL_GetError());
        }
    }
}

// The clock as a seed, for a match with no seed of its own.
uint64_t clockSeed() {
    const auto sinceEpoch = std::chrono::system_clock::now().time_since_epoch();
    return static_cast<uint64_t>(sinceEpoch.count());
}

// The match seed: from the command line, or from the system clock.
uint64_t matchSeed(const Options &options) { return options.seed.value_or(clockSeed()); }

// One match, and what the app remembers of it from frame to frame.
struct MatchSession {
    Match match;
    Spectator spectator{kHumanSlot};
    HudState hud;
    float alpha = 1.0f;   // of the last frame that ran ticks. A menu over the match keeps it
    bool hasHuman = true; // false: slot 0 is a bot too, and the camera has its angles
};

// The part of the settings that changes the window.
struct DisplayMode {
    bool fullscreen = false;
    std::optional<ScreenSize> resolution;
    bool operator==(const DisplayMode &) const = default;
};

DisplayMode displayModeOf(const Settings &settings) {
    return {.fullscreen = settings.fullscreen, .resolution = settings.resolution};
}

// Everything that an event or a frame can change: the app states of ADR 11.
struct Game {
    SDL_Window *window;
    Renderer &renderer;
    Audio &audio;
    std::string assetDir;
    std::optional<std::string> settingsPath; // empty: nothing is saved
    PlayerInput input;
    MenuState menu;
    std::unique_ptr<MatchSession> session; // empty: no match
    TickClock clock;
    DisplayMode display;              // that the window has
    std::string failure;              // why a match did not start. It ends the program
    const Options &options;           // of the run. `--quality` holds for all of it
    Quality quality;                  // of the last frame, to log each change
    ScreenSize drawnSize;             // of the last frame, in pixels
    FrameSample sample;               // the times of the frame that runs
    std::vector<FrameSample> samples; // of a benchmark: one for each frame that ended
};

// Where the human looks at the start: as the spawn point does.
ViewAngles startView(const Match &match) {
    const PlayerState &human = match.world().state().players[kHumanSlot];
    return {.yaw = human.yaw, .pitch = human.pitch};
}

// Starts a match and builds its level. Empty, with the reason in `failure`, when it does not start.
// With `hasHuman` false a bot has slot 0 too.
std::unique_ptr<MatchSession> startSession(const Options &options, const std::string &assetDir,
                                           uint64_t seed, bool hasHuman, Renderer &renderer,
                                           std::string &failure) {
    auto session = std::make_unique<MatchSession>();
    session->hasHuman = hasHuman;
    if (MatchStart start = session->match.start(options, assetDir, seed, hasHuman); !start.ok) {
        failure = std::move(start.message);
        return nullptr;
    }
    renderer.loadLevel(session->match.world().map());
    return session;
}

// A new match gets a fresh input state and the view of the spawn point.
void beginMatch(Game &game, const Options &options, uint64_t seed, bool hasHuman) {
    game.session =
        startSession(options, game.assetDir, seed, hasHuman, game.renderer, game.failure);
    if (!game.session) {
        return;
    }
    game.input.actions = InputState{};
    game.input.actions.setZoomMode(game.menu.settings.zoomMode);
    game.input.view = startView(game.session->match);
    game.clock = TickClock(nowNs()); // the start took time that is no time of the match
}

// The settings that the loop does not read from the menu state in each frame.
void applySettings(Game &game, const Settings &old) {
    const Settings &settings = game.menu.settings;
    if (settings.masterVolume != old.masterVolume) {
        game.audio.setMasterVolume(settings.masterVolume);
    }
    if (settings.vsync != old.vsync) {
        setVsync(settings.vsync);
    }
    if (settings.speedMeter != old.speedMeter) {
        game.input.speedMeterOn = settings.speedMeter;
    }
    if (settings.fps != old.fps) {
        game.input.fpsOn = settings.fps;
    }
    if (settings.keys != old.keys) {
        game.input.actions = InputState{}; // a held key can have another action now
    }
    game.input.actions.setZoomMode(settings.zoomMode);
}

// One input of the menu state model, and what the app does for the new state: it starts or
// destroys the match, saves changed settings and applies them.
void stepMenu(Game &game, const MenuInput &made) {
    const MenuState before = game.menu;
    game.menu = menuStep(before, made, clockSeed());
    const MenuState &menu = game.menu;
    if (before.screen == Screen::Draft && menu.screen == Screen::Playing) {
        beginMatch(game, menuOptions(menu), menu.draft.seed, true);
    }
    if (before.screen == Screen::Playing && menu.screen == Screen::Results) {
        logInfo("match: end"); // the match stays for the result screen
    }
    if (menu.screen == Screen::Main) {
        game.session.reset();
    }
    if (menu.settings != before.settings) {
        if (game.settingsPath && !saveSettings(*game.settingsPath, menu.settings)) {
            logWarn("the settings file cannot be written: " + *game.settingsPath);
        }
        applySettings(game, before.settings);
    }
    // A step through the list of resolutions does not switch the display each time.
    if (menu.screen != Screen::Adjust && displayModeOf(menu.settings) != game.display) {
        setWindowMode(game.window, menu.settings);
        game.display = displayModeOf(menu.settings);
    }
}

// True on a screen that shows rows.
bool hasMenu(Screen screen) { return screen != Screen::Playing && screen != Screen::Quit; }

// The menu row under a point of the window, -1: none. SDL gives the mouse in window coordinates,
// and the layout is in pixels.
int menuRowUnder(const Game &game, glm::vec2 windowPoint) {
    int width = 0;
    int height = 0;
    SDL_GetWindowSizeInPixels(game.window, &width, &height);
    if (!hasMenu(game.menu.screen) || width <= 0 || height <= 0) {
        return -1;
    }
    const MenuLayout layout = menuLayout(menuView(game.menu, width, height), game.renderer.font());
    return menuRowAt(layout, windowPoint * SDL_GetWindowPixelDensity(game.window));
}

// The press or the release of a key or a mouse button. Each press goes to the menu state model
// first, and outside a match no press reaches the input state. `canPlay` is false while the input
// belongs to a panel or to the desktop: only the debug overlay then takes a press. `item` is the
// menu row under the mouse, -1: none.
void handleInput(std::string_view name, bool isDown, bool isRepeat, bool canPlay, int item,
                 Game &game) {
    PlayerInput &input = game.input;
    const std::optional<Action> action = boundAction(game.menu.settings.keys, name);
    if (!isDown) {
        if (action) {
            input.actions.release(*action);
        }
        return;
    }
    const std::optional<MenuInput> made =
        canPlay ? menuInputFor(game.menu, name, item) : std::nullopt;
    // The fixed keys of a menu work whatever the bindings are (decision 605), so on a screen with
    // rows the debug overlay takes only a press that the menu does not take. The key screen takes
    // every key, also this one.
    const bool overlayKey =
        action == Action::DebugOverlay && game.menu.screen != Screen::KeyCapture;
    if (overlayKey && !made) {
        if (!isRepeat) {
            input.overlayOpen = !input.overlayOpen;
        }
        return;
    }
    if (!canPlay) {
        return;
    }
    if (made) {
        // A held key repeats only the move of the selection.
        const bool repeats = made->kind == MenuInputKind::Up || made->kind == MenuInputKind::Down;
        if (!isRepeat || repeats) {
            stepMenu(game, *made);
        }
        return;
    }
    if (game.menu.screen == Screen::Playing && action && !isRepeat) {
        input.actions.press(*action);
    }
}

void handleKey(const SDL_KeyboardEvent &key, Game &game) {
    if (key.down && key.scancode == SDL_SCANCODE_RETURN && (key.mod & SDL_KMOD_ALT) != 0) {
        if (!key.repeat) {
            toggleFullscreen(game.window); // no binding can change this key
        }
        return;
    }
    const bool canPlay = !ImGui::GetIO().WantTextInput; // a field of the panel takes the key
    handleInput(SDL_GetScancodeName(key.scancode), key.down, key.repeat, canPlay, -1, game);
}

std::optional<MouseButton> mouseButtonOf(uint8_t sdlButton) {
    switch (sdlButton) {
    case SDL_BUTTON_LEFT:
        return MouseButton::Left;
    case SDL_BUTTON_RIGHT:
        return MouseButton::Right;
    case SDL_BUTTON_MIDDLE:
        return MouseButton::Middle;
    case SDL_BUTTON_X1:
        return MouseButton::X1;
    case SDL_BUTTON_X2:
        return MouseButton::X2;
    default:
        return std::nullopt;
    }
}

void handleMouseButton(const SDL_MouseButtonEvent &button, Game &game) {
    const std::optional<MouseButton> named = mouseButtonOf(button.button);
    if (!named) {
        return;
    }
    // In a match the captured mouse plays. In a menu a click on a panel of Dear ImGui is not a
    // click on the menu.
    const bool canPlay = game.menu.screen == Screen::Playing ? game.input.captured
                                                             : !ImGui::GetIO().WantCaptureMouse;
    const int item = button.down ? menuRowUnder(game, {button.x, button.y}) : -1;
    handleInput(mouseButtonName(*named), button.down, false, canPlay, item, game);
}

void handleEvent(const SDL_Event &event, Game &game) {
    PlayerInput &input = game.input;
    switch (event.type) {
    case SDL_EVENT_QUIT:
        input.quit = true;
        break;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        handleKey(event.key, game);
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if (input.captured) {
            input.view =
                applyMouse(input.view, event.motion.xrel, event.motion.yrel, input.sensitivity);
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        handleMouseButton(event.button, game);
        break;
    default:
        break;
    }
}

// A benchmark has no player: a key or a mouse button would pause the match, or move the camera
// of the spectator, and the report would not show it. Only the close of the window reaches it.
bool reachesGame(const SDL_Event &event, const Options &options) {
    return !options.benchmark || event.type == SDL_EVENT_QUIT;
}

// Captures or releases the mouse when the rule of PLAN 4 changes its answer. A change that fails is
// tried again in every frame and logged once.
void updateCapture(Game &game) {
    PlayerInput &input = game.input;
    const bool hasFocus = (SDL_GetWindowFlags(game.window) & SDL_WINDOW_INPUT_FOCUS) != 0;
    const bool captured =
        mouseCaptured(input.overlayOpen, hasFocus, game.menu.screen != Screen::Playing);
    if (captured == input.captured) {
        input.captureFailed = false;
        return;
    }
    if (!SDL_SetWindowRelativeMouseMode(game.window, captured)) {
        if (!input.captureFailed) {
            logWarn(std::string("the relative mouse mode does not change: ") + SDL_GetError());
        }
        input.captureFailed = true;
        return;
    }
    input.captured = captured;
    if (!captured) {
        input.actions.releaseMouseButtons(game.menu.settings.keys);
    }
}

// How one frame sees the match.
struct FrameEye {
    int viewSlot = kHumanSlot;
    float alpha = 1.0f; // between the last two states, 0 to 1
    Camera camera;
    float horizontalFov = kDefaultHorizontalFov;
};

// Through the eyes of the human, who turns the camera with `view`, or of the player that the human
// watches. In a match with no human every slot is a watched player. `horizontalFov` is that of the
// settings.
FrameEye frameEye(const Match &match, bool hasHuman, int viewSlot, ViewAngles view, float alpha,
                  float horizontalFov) {
    const WorldState &previous = match.previous();
    const WorldState &current = match.world().state();
    return {
        .viewSlot = viewSlot,
        .alpha = alpha,
        .camera = hasHuman && viewSlot == kHumanSlot
                      ? viewCamera(previous, current, alpha, viewSlot, view.yaw, view.pitch)
                      : spectatorCamera(previous, current, alpha, viewSlot),
        .horizontalFov = zoomedFov(current, viewSlot, horizontalFov),
    };
}

// The wire box of every player but `viewSlot` at its current state. The drawn box is blended, so
// the gap between the two is the delay of the drawing.
std::vector<DebugLine> playerLines(const WorldState &state, int viewSlot) {
    std::vector<DebugLine> lines;
    const PlayerBoxes players = playerBoxes(state, state, 1.0f, viewSlot);
    for (int index = 0; index < players.count; ++index) {
        const PlayerBox &box = players.boxes[static_cast<std::size_t>(index)];
        addBoxLines(lines, box.mins, box.maxs, kPlayerLineColor);
    }
    return lines;
}

// The panels of Dear ImGui. The tuning panel and the speed meter need a match.
void drawUi(PlayerInput &input, MatchSession *session, double frameMs, double tickMs) {
    if (input.overlayOpen) {
        drawDebugOverlay(frameMs, tickMs, input.speedMeterOn, input.navLinesOn);
        if (session != nullptr) {
            MoveTuning tuning = session->match.world().config().move;
            if (drawMoveTuningPanel(tuning)) {
                session->match.setMoveTuning(tuning);
            }
        }
    }
    if (input.speedMeterOn && session != nullptr) {
        const auto viewSlot = static_cast<std::size_t>(session->spectator.viewSlot());
        drawSpeedMeter(horizontalSpeed(session->match.world().state().players[viewSlot].velocity));
    }
    if (input.fpsOn) {
        drawFps();
    }
}

// Moves the view slot after a tick, turns `view` at a round start, then hands the events of the
// tick to the effects and the HUD. `buttons` are those of the command of the human. Call it once
// after each tick.
void showTick(const Match &match, uint16_t buttons, Spectator &spectator, ViewAngles &view,
              Renderer &renderer, HudState &hud) {
    const World &world = match.world();
    spectator.tick(world.state(), match.botTeam(teamOf(kHumanSlot)).escortSlot(), buttons);
    view = roundStartView(world, kHumanSlot).value_or(view);
    renderer.tick(world.events(), world.state());
    tickHud(hud, world.events(), spectator.viewSlot());
}

// One line for each quality that a run draws with: `quality=low shadow=off`.
void logQuality(Quality quality) {
    logInfo(std::string("quality=") + (quality == Quality::Low ? "low" : "high") +
            " shadow=" + (renderPasses(quality).shadow ? "on" : "off"));
}

// The world of the frame. The size is in pixels.
void drawWorld(Renderer &renderer, const Match &match, const FrameEye &eye, Quality quality,
               std::span<const DebugLine> lines, int width, int height) {
    renderer.draw(
        {
            .previous = match.previous(),
            .current = match.world().state(),
            .alpha = eye.alpha,
            .viewSlot = eye.viewSlot,
            .camera = eye.camera,
            .horizontalFov = eye.horizontalFov,
            .lines = lines,
            .quality = quality,
        },
        width, height);
}

// The HUD over the world of the frame. The size is in pixels.
void drawHudOver(Renderer &renderer, const Match &match, const HudState &hud, const FrameEye &eye,
                 const KeyBindings &keys, bool scoreboardOn, int width, int height) {
    if (width <= 0 || height <= 0) {
        return; // a minimized window
    }
    const World &world = match.world();
    const HudLayout layout = hudLayout(
        {
            .state = world.state(),
            .config = world.config(),
            .viewSlot = eye.viewSlot,
            .width = width,
            .height = height,
            .horizontalFov = eye.horizontalFov,
            .scoreboardOn = scoreboardOn,
            .team =
                HudTeamView{
                    .humanSlot = kHumanSlot,
                    .previous = match.previous(),
                    .alpha = eye.alpha,
                    .camera = eye.camera,
                    .map = &world.map(),
                    .nextPlayerKey = inputOf(keys, Action::Fire),
                    .fastForwardKey = inputOf(keys, Action::Jump),
                },
        },
        hud, renderer.font());
    drawHud(renderer, layout, width, height);
}

// The human hears from where the camera is.
void moveListener(Audio &audio, const Camera &camera) {
    audio.setListener(camera.eye, viewForward(camera.yaw, camera.pitch));
}

// The match of the frame, also behind a menu: there it stands still. Writes the times of the world
// and of the HUD into the sample of the frame.
void drawMatch(Game &game, int width, int height) {
    const PlayerInput &input = game.input;
    const MatchSession &session = *game.session;
    const Match &match = session.match;
    const FrameEye eye = frameEye(match, session.hasHuman, session.spectator.viewSlot(), input.view,
                                  session.alpha, game.menu.settings.horizontalFov);
    moveListener(game.audio, eye.camera);
    std::vector<DebugLine> lines;
    if (input.overlayOpen) {
        lines = playerLines(match.world().state(), eye.viewSlot);
        if (input.navLinesOn) {
            const std::vector<DebugLine> graphLines = navLines(match.navGraph());
            lines.insert(lines.end(), graphLines.begin(), graphLines.end());
        }
    }
    // The title of a menu over the match stands where the score panel of the HUD is. The result
    // screen keeps the HUD: it is the scoreboard.
    const bool hudOn = game.menu.screen == Screen::Playing || game.menu.screen == Screen::Results;
    const int64_t worldStartNs = nowNs();
    drawWorld(game.renderer, match, eye, game.quality, lines, width, height);
    const int64_t worldEndNs = nowNs();
    game.sample.worldNs = worldEndNs - worldStartNs;
    if (hudOn) {
        drawHudOver(game.renderer, match, session.hud, eye, game.menu.settings.keys,
                    input.actions.isHeld(Action::Scoreboard), width, height);
        game.sample.hudNs = nowNs() - worldEndNs;
    }
}

// The rows of the screen over the frame, with the row under the mouse marked.
void drawMenu(const Game &game, int width, int height) {
    if (!hasMenu(game.menu.screen) || width <= 0 || height <= 0) {
        return;
    }
    MenuView view = menuView(game.menu, width, height);
    if (!ImGui::GetIO().WantCaptureMouse) {
        float x = 0.0f;
        float y = 0.0f;
        SDL_GetMouseState(&x, &y);
        view.pointed = menuRowUnder(game, {x, y});
    }
    game.renderer.draw2d(menuLayout(view, game.renderer.font()).list, width, height);
}

// Draws the frame and writes the times of its phases into the sample of the frame.
void drawFrame(Game &game, double frameMs, double tickMs) {
    FrameSample &sample = game.sample;
    // Dear ImGui gets a frame also with the overlay closed, so that its event queue stays empty.
    const int64_t uiStartNs = nowNs();
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    drawUi(game.input, game.session.get(), frameMs, tickMs);
    ImGui::Render();
    sample.uiNs = nowNs() - uiStartNs;

    // The flag is never written into the settings: the menu changes and saves only the setting.
    if (const Quality quality = activeQuality(game.options, game.menu.settings);
        quality != game.quality) {
        game.quality = quality;
        logQuality(quality);
    }
    int width = 0;
    int height = 0;
    SDL_GetWindowSizeInPixels(game.window, &width, &height);
    game.drawnSize = {.width = width, .height = height};
    if (game.session) {
        drawMatch(game, width, height);
    } else {
        Renderer::clear(width, height);
    }
    // The rows of a menu and the panels count as HUD time.
    const int64_t overStartNs = nowNs();
    drawMenu(game, width, height);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    const int64_t swapStartNs = nowNs();
    sample.hudNs += swapStartNs - overStartNs;
    SDL_GL_SwapWindow(game.window);
    sample.swapNs = nowNs() - swapStartNs;
}

// The loop of ADR 7 over the app states of ADR 11. It ends when the window closes, on the screen
// `Quit`, after `tickLimit` ticks or when a match does not start. Only the screen `Playing` ticks
// the world. On every other screen the ticks count the time that passes. A benchmark keeps one
// sample for each frame. Returns the ticks that ran.
int64_t runLoop(Game &game, std::optional<int64_t> tickLimit) {
    PlayerInput &input = game.input;
    int64_t ticks = 0;
    int64_t frames = 0;
    double tickMs = 0.0;
    int64_t frameStartNs = nowNs();
    game.clock = TickClock(frameStartNs);

    const auto onTick = [&](const UserCmd &cmd) {
        MatchSession &session = *game.session;
        const World &world = session.match.world();
        const int64_t startNs = nowNs();
        session.match.tick(cmd);
        ++ticks;
        tickMs = toMilliseconds(nowNs() - startNs);
        showTick(session.match, cmd.buttons, session.spectator, input.view, game.renderer,
                 session.hud);
        if (roundStartView(world, kHumanSlot)) {
            input.actions.endToggledZoom();
        }
        game.audio.tick(world.events(), world.state(), session.spectator.viewSlot());
    };

    while (!input.quit && game.failure.empty() && game.menu.screen != Screen::Quit &&
           (!tickLimit || ticks < *tickLimit)) {
        const int64_t previousStartNs = frameStartNs;
        frameStartNs = nowNs();
        FrameSample &sample = game.sample;
        sample = {};

        if (game.session) {
            input.sensitivity =
                zoomedSensitivity(game.session->match.world().state(), kHumanSlot,
                                  game.menu.settings.sensitivity, game.menu.settings.horizontalFov);
        }
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (reachesGame(event, game.options)) {
                ImGui_ImplSDL3_ProcessEvent(&event);
                handleEvent(event, game);
            }
        }
        updateCapture(game);

        const int64_t ticksLeft = tickLimit ? *tickLimit - ticks : kMaxTicksPerFrame;
        const int maxTicks = static_cast<int>(std::min<int64_t>(ticksLeft, kMaxTicksPerFrame));
        if (game.menu.screen == Screen::Playing && game.session) {
            MatchSession &session = *game.session;
            const int64_t tickStartNs = nowNs();
            sample.ticks = runFrameTicks(game.clock, input.actions, input.view, tickStartNs,
                                         maxTicks, onTick, session.spectator.speed());
            sample.tickNs = nowNs() - tickStartNs;
            session.alpha = game.clock.alpha();
            if (session.match.world().state().phase == MatchPhase::MatchEnd) {
                stepMenu(game, {.kind = MenuInputKind::MatchEnd});
            }
        } else {
            sample.ticks = std::min(game.clock.advance(nowNs()), maxTicks);
            ticks += sample.ticks;
        }

        drawFrame(game, toMilliseconds(frameStartNs - previousStartNs), tickMs);
        ++frames;

        const int64_t waitNs =
            frameLimitWaitNs(nowNs() - frameStartNs, game.menu.settings.frameLimit);
        SDL_DelayPrecise(static_cast<uint64_t>(waitNs));
        if (game.options.benchmark) {
            sample.frameNs = nowNs() - frameStartNs;
            game.samples.push_back(sample);
        }
    }
    logInfo("ticks=" + std::to_string(ticks) + " frames=" + std::to_string(frames));
    logInfo("audio: started " + std::to_string(game.audio.started()) + " sounds");
    return ticks;
}

// Opens the CSV file `name` (UTF-8) of a benchmark. False, with one log line, when it does not
// open. No message box: it would block a run in a script.
bool openBenchmarkFile(const std::string &name, std::ofstream &file) {
    file.open(utf8Path(name), std::ios::binary | std::ios::trunc);
    if (!file) {
        logError("the benchmark file does not open: " + name);
    }
    return file.is_open();
}

// Writes the CSV file `name` of a benchmark, then its report to stdout. Returns the exit code.
int finishBenchmark(const Game &game, const std::string &name, uint64_t seed, int64_t ticks,
                    std::ofstream &file) {
    file << benchmarkCsv(game.samples);
    file.close();
    if (!file) {
        logError("the benchmark file cannot be written: " + name);
        return 1;
    }
    const BenchmarkRun run{
        .seed = seed,
        .ticks = ticks,
        .hash = game.session ? game.session->match.world().hash() : 0,
        .size = game.drawnSize,
        .quality = game.quality,
    };
    std::cout << benchmarkReport(run, game.samples);
    if (!std::cout.flush()) {
        logError("the report cannot be written");
        return 1;
    }
    return 0;
}

// Starts the match of the command line, if it has one, and runs the loop. A benchmark has its own
// seed and tick count when the command line names none, and writes its samples and its report into
// `benchmarkFile` and to stdout. A benchmark that ends before its tick count is an error. Returns
// the exit code of a run whose match started.
int runSession(Game &game, std::ofstream &benchmarkFile) {
    const Options &options = game.options;
    const std::optional<std::string> &benchmark = options.benchmark;
    const uint64_t seed = benchmark ? options.seed.value_or(kBenchmarkSeed) : matchSeed(options);
    std::optional<int64_t> tickLimit = options.ticks;
    if (benchmark) {
        const int64_t ticks = options.ticks.value_or(kBenchmarkTicks);
        tickLimit = ticks;
        // ponytail: a run longer than the default grows the list inside a frame. Raise the room
        // when such a run becomes the run of record.
        game.samples.reserve(static_cast<std::size_t>(std::min(ticks, kBenchmarkTicks) *
                                                      kBenchmarkMaxFrameRate / kTickRate));
    }
    if (game.menu.screen == Screen::Playing) {
        beginMatch(game, options, seed, !benchmark);
    }
    if (!game.failure.empty()) {
        return 1;
    }
    const int64_t ticks = runLoop(game, tickLimit);
    if (!benchmark) {
        return 0;
    }
    if (ticks < *tickLimit) {
        // The window closed first. A part of the run is no measurement: no CSV row and no report.
        logError("the benchmark ended after " + std::to_string(ticks) + " of " +
                 std::to_string(*tickLimit) + " ticks");
        return 1;
    }
    return finishBenchmark(game, *benchmark, seed, ticks, benchmarkFile);
}

// Runs the ticks of `options` with a human who does nothing, then draws one frame off-screen and
// saves it. It reads no clock and no settings, so one seed always gives one picture for each
// quality: that of `--quality`, or the default. Returns the exit code.
int runScreenshot(const Options &options, const std::string &file, ScreenSize size, Match &match,
                  Renderer &renderer) {
    ViewAngles view = startView(match);
    Spectator spectator(kHumanSlot);
    HudState hud;
    for (int64_t tick = 0; tick < options.ticks.value_or(0); ++tick) {
        UserCmd cmd{};
        cmd.yaw = view.yaw;
        cmd.pitch = view.pitch;
        match.tick(cmd);
        showTick(match, cmd.buttons, spectator, view, renderer, hud);
    }
    ScreenshotTarget target;
    if (!target.begin(size.width, size.height)) {
        logError("OpenGL cannot draw a screenshot of this size");
        return 1;
    }
    const Quality quality = activeQuality(options, Settings{});
    logQuality(quality);
    const FrameEye eye =
        frameEye(match, true, spectator.viewSlot(), view, 1.0f, kDefaultHorizontalFov);
    drawWorld(renderer, match, eye, quality, {}, size.width, size.height);
    drawHudOver(renderer, match, hud, eye, defaultKeyBindings(), false, size.width, size.height);
    if (!target.save(file)) {
        logError("the screenshot cannot be saved: " + file);
        return 1;
    }
    logInfo("screenshot: " + file);
    return 0;
}

// Opens the window and runs the game in it: the match of the command line when it has a match
// flag, else the main menu (PLAN 11). For a screenshot the window stays hidden, the settings are
// the defaults and no menu opens. A benchmark (PLAN 11) starts straight into a match with a bot in
// every slot, with the settings of `benchmarkSettings` and no settings file. Returns the exit code.
int runGame(const Options &options, const std::optional<std::string> &settingsDir) {
    const bool isBenchmark = options.benchmark.has_value();
    // The file of a benchmark opens before the window, so a wrong name does not cost a whole run.
    std::ofstream benchmarkFile;
    if (options.benchmark && !openBenchmarkFile(*options.benchmark, benchmarkFile)) {
        return 1;
    }
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return startupFailure(std::string("SDL does not start: ") + SDL_GetError());
    }
    std::optional<std::string> settingsPath;
    std::vector<ScreenSize> modes;
    if (!options.screenshot && !isBenchmark) {
        modes = displaySizes();
        if (settingsDir) {
            settingsPath = *settingsDir + kSettingsFile;
        }
    }
    Settings settings = isBenchmark ? benchmarkSettings() : Settings{};
    if (settingsPath) {
        settings = readSettings(*settingsPath, modes);
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, kDepthBits);
    const SDL_WindowFlags windowFlags =
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | (options.screenshot ? SDL_WINDOW_HIDDEN : 0);
    const ScreenSize windowSize = settings.resolution.value_or(kDefaultWindowSize);
    const WindowPtr window(
        SDL_CreateWindow(kDisplayNameAndVersion, windowSize.width, windowSize.height, windowFlags),
        SDL_DestroyWindow);
    if (!window) {
        return startupFailure(std::string("the window does not open: ") + SDL_GetError());
    }
    const ContextPtr context(SDL_GL_CreateContext(window.get()), SDL_GL_DestroyContext);
    if (!context) {
        return startupFailure(std::string("no OpenGL 4.1 context: ") + SDL_GetError());
    }
    setVsync(settings.vsync);
    if (!loadGl(SDL_GL_GetProcAddress)) {
        return startupFailure("the OpenGL functions do not load");
    }

    const std::optional<std::string> assetFolder = findAssetDir();
    if (!assetFolder) {
        return startupFailure(noAssetDir());
    }
    const std::string &assetDir = *assetFolder;
    Renderer renderer;
    if (const RendererStart start = renderer.init(assetDir); !start.ok) {
        return startupFailure(start.message);
    }
    if (options.screenshot && options.size) {
        Match match;
        if (const MatchStart start = match.start(options, assetDir, matchSeed(options));
            !start.ok) {
            return startupFailure(start.message);
        }
        renderer.loadLevel(match.world().map());
        return runScreenshot(options, *options.screenshot, *options.size, match, renderer);
    }

    Audio audio;
    if (const AudioStart start = audio.init(assetDir, AudioDevice::Default); !start.ok) {
        return startupFailure(start.message);
    }
    if (audio.deviceOpen()) {
        logInfo("audio: device open");
    } else {
        logWarn("audio: no sound device, sound is off");
    }
    audio.setMasterVolume(settings.masterVolume);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr; // no imgui.ini in the working directory
    if (!ImGui_ImplSDL3_InitForOpenGL(window.get(), context.get()) ||
        !ImGui_ImplOpenGL3_Init("#version 410 core")) {
        return startupFailure("Dear ImGui does not start");
    }

    setWindowMode(window.get(), settings);
    Game game{
        .window = window.get(),
        .renderer = renderer,
        .audio = audio,
        .assetDir = assetDir,
        .settingsPath = settingsPath,
        .input = {},
        .menu = menuStart(firstScreen(options), settings, modes),
        .session = nullptr,
        .clock = TickClock(nowNs()),
        .display = displayModeOf(settings),
        .failure = {},
        .options = options,
        .quality = activeQuality(options, settings),
        .drawnSize = {},
        .sample = {},
        .samples = {},
    };
    logQuality(game.quality);
    game.input.speedMeterOn = settings.speedMeter;
    game.input.fpsOn = settings.fps;
    const int exitCode = runSession(game, benchmarkFile);
    game.session.reset(); // the match of a run that ends in a menu over it

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    // A match that does not start is a startup failure, also from the menu (ADR 11).
    return game.failure.empty() ? exitCode : startupFailure(game.failure);
}

// Runs bots only and prints the report to stdout. It opens no window, no sound device and no
// message box, which would block a run in a script. Returns the exit code.
int runWithoutWindow(const Options &options) {
    const std::optional<std::string> assetDir = findAssetDir();
    if (!assetDir) {
        logError(noAssetDir());
        return 1;
    }
    return headlessMain(options, *assetDir, matchSeed(options), std::cout);
}

} // namespace

int runApp(int argc, char **argv) {
    std::vector<std::string_view> args;
    for (int index = 1; index < argc; ++index) {
        args.emplace_back(argv[index]);
    }
    const ParseResult parsed = parseArgs(args);
    // Before the log file opens: --version must not replace the log of the last run.
    if (parsed.ok && parsed.options.showVersion) {
        std::cout << kDisplayNameAndVersion << '\n';
        return 0;
    }

    const std::optional<std::string> settingsDir = findSettingsDir();
    openLogFile(settingsDir);
    logInfo(kDisplayNameAndVersion);

    if (!parsed.ok) {
        // No message box: it would block a run in a script.
        logError(parsed.message);
        return 1;
    }

    const int exitCode = parsed.options.headless ? runWithoutWindow(parsed.options)
                                                 : runGame(parsed.options, settingsDir);
    SDL_Quit();
    return exitCode;
}

} // namespace p341
