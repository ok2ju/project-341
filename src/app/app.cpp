#include "app/app.h"

#include "app/headless.h"
#include "app/input.h"
#include "app/loop.h"
#include "app/match.h"
#include "app/nav_lines.h"
#include "app/options.h"
#include "app/settings.h"
#include "app/spectator.h"
#include "app/zoom.h"
#include "audio/audio.h"
#include "core/config.h"
#include "core/log.h"
#include "core/names.h"
#include "render/camera.h"
#include "render/debug_lines.h"
#include "render/gl.h"
#include "render/renderer.h"
#include "render/screenshot.h"
#include "sim/view.h"
#include "ui/debug_overlay.h"
#include "ui/hud.h"

#include <SDL3/SDL.h>
#include <glm/glm.hpp>
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl3.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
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

using WindowPtr = std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)>;
using ContextPtr = std::unique_ptr<SDL_GLContextState, decltype(&SDL_GL_DestroyContext)>;

// What the player does with the window. handleEvent and updateCapture change it.
struct PlayerInput {
    InputState actions;
    KeyBindings keys;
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

void openLogFile(const std::string &settingsDir) {
    const std::string logPath = settingsDir + kExecutableName + ".log";
    if (!logOpenFile(logPath)) {
        logWarn("the log file does not open: " + logPath);
    }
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
// edit.
Settings readSettings(const std::string &settingsDir) {
    const std::string path = settingsDir + kSettingsFile;
    const Settings settings = loadSettings(path, displaySizes());
    if (readConfig(path).status == ConfigStatus::Missing && !saveSettings(path, settings)) {
        logWarn("the settings file cannot be written: " + path);
    }
    return settings;
}

void setFullscreen(SDL_Window *window, bool isOn) {
    if (!SDL_SetWindowFullscreen(window, isOn)) {
        logWarn(std::string("fullscreen does not change: ") + SDL_GetError());
    }
}

void toggleFullscreen(SDL_Window *window) {
    setFullscreen(window, (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) == 0);
}

// Gives the window the resolution of the settings for each time it is in fullscreen, now or after
// Alt+Enter. Without one, fullscreen keeps the desktop mode.
void setWindowMode(SDL_Window *window, const Settings &settings) {
    if (settings.resolution) {
        SDL_DisplayMode mode{};
        if (!SDL_GetClosestFullscreenDisplayMode(SDL_GetPrimaryDisplay(),
                                                 settings.resolution->width,
                                                 settings.resolution->height, 0.0f, true, &mode) ||
            !SDL_SetWindowFullscreenMode(window, &mode)) {
            logWarn(std::string("the resolution does not change: ") + SDL_GetError());
        }
    }
    if (settings.fullscreen) {
        setFullscreen(window, true);
    }
}

// The press or the release of a key or a mouse button. `canPlay` is false while the input belongs
// to a panel or to the desktop: only the debug overlay then takes a press.
void handleInput(std::string_view name, bool isDown, bool canPlay, PlayerInput &input) {
    const std::optional<Action> action = boundAction(input.keys, name);
    if (!action) {
        return;
    }
    if (!isDown) {
        input.actions.release(*action);
    } else if (*action == Action::DebugOverlay) {
        input.overlayOpen = !input.overlayOpen;
    } else if (canPlay) {
        input.actions.press(*action);
    }
}

void handleKey(const SDL_KeyboardEvent &key, SDL_Window *window, PlayerInput &input) {
    if (key.repeat) {
        return;
    }
    if (key.down && key.scancode == SDL_SCANCODE_RETURN && (key.mod & SDL_KMOD_ALT) != 0) {
        toggleFullscreen(window); // no binding can change this key
        return;
    }
    const bool canPlay = !ImGui::GetIO().WantTextInput; // a field of the panel takes the key
    handleInput(SDL_GetScancodeName(key.scancode), key.down, canPlay, input);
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

void handleEvent(const SDL_Event &event, SDL_Window *window, PlayerInput &input) {
    switch (event.type) {
    case SDL_EVENT_QUIT:
        input.quit = true;
        break;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        handleKey(event.key, window, input);
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if (input.captured) {
            input.view =
                applyMouse(input.view, event.motion.xrel, event.motion.yrel, input.sensitivity);
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (const std::optional<MouseButton> button = mouseButtonOf(event.button.button)) {
            handleInput(mouseButtonName(*button), event.button.down, input.captured, input);
        }
        break;
    default:
        break;
    }
}

// Captures or releases the mouse when the rule of PLAN 4 changes its answer. A change that fails is
// tried again in every frame and logged once.
void updateCapture(SDL_Window *window, PlayerInput &input) {
    const bool hasFocus = (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) != 0;
    const bool captured = mouseCaptured(input.overlayOpen, hasFocus, false);
    if (captured == input.captured) {
        input.captureFailed = false;
        return;
    }
    if (!SDL_SetWindowRelativeMouseMode(window, captured)) {
        if (!input.captureFailed) {
            logWarn(std::string("the relative mouse mode does not change: ") + SDL_GetError());
        }
        input.captureFailed = true;
        return;
    }
    input.captured = captured;
    if (!captured) {
        input.actions.releaseMouseButtons(input.keys);
    }
}

// The match seed: from the command line, or from the system clock.
uint64_t matchSeed(const Options &options) {
    const auto sinceEpoch = std::chrono::system_clock::now().time_since_epoch();
    return options.seed.value_or(static_cast<uint64_t>(sinceEpoch.count()));
}

// How one frame sees the match.
struct FrameEye {
    int viewSlot = kHumanSlot;
    float alpha = 1.0f; // between the last two states, 0 to 1
    Camera camera;
    float horizontalFov = kDefaultHorizontalFov;
};

// Through the eyes of the human, who turns the camera with `view`, or of the player that the human
// watches. `horizontalFov` is that of the settings.
FrameEye frameEye(const Match &match, int viewSlot, ViewAngles view, float alpha,
                  float horizontalFov) {
    const WorldState &previous = match.previous();
    const WorldState &current = match.world().state();
    return {
        .viewSlot = viewSlot,
        .alpha = alpha,
        .camera = viewSlot == kHumanSlot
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

void drawUi(PlayerInput &input, Match &match, int viewSlot, double frameMs, double tickMs) {
    if (input.overlayOpen) {
        drawDebugOverlay(frameMs, tickMs, input.speedMeterOn, input.navLinesOn);
        MoveTuning tuning = match.world().config().move;
        if (drawMoveTuningPanel(tuning)) {
            match.setMoveTuning(tuning);
        }
    }
    if (input.speedMeterOn) {
        const PlayerState &viewer =
            match.world().state().players[static_cast<std::size_t>(viewSlot)];
        drawSpeedMeter(horizontalSpeed(viewer.velocity));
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

// The world and the HUD over it. The size is in pixels.
void drawView(Renderer &renderer, const Match &match, const HudState &hud, const FrameEye &eye,
              const KeyBindings &keys, bool scoreboardOn, std::span<const DebugLine> lines,
              int width, int height) {
    const World &world = match.world();
    renderer.draw(
        {
            .previous = match.previous(),
            .current = world.state(),
            .alpha = eye.alpha,
            .viewSlot = eye.viewSlot,
            .camera = eye.camera,
            .horizontalFov = eye.horizontalFov,
            .lines = lines,
        },
        width, height);
    if (width <= 0 || height <= 0) {
        return; // a minimized window
    }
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

void drawFrame(SDL_Window *window, PlayerInput &input, Match &match, Renderer &renderer,
               const HudState &hud, const FrameEye &eye, double frameMs, double tickMs) {
    // Dear ImGui gets a frame also with the overlay closed, so that its event queue stays empty.
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    drawUi(input, match, eye.viewSlot, frameMs, tickMs);
    ImGui::Render();

    int width = 0;
    int height = 0;
    SDL_GetWindowSizeInPixels(window, &width, &height);
    std::vector<DebugLine> lines;
    if (input.overlayOpen) {
        lines = playerLines(match.world().state(), eye.viewSlot);
        if (input.navLinesOn) {
            const std::vector<DebugLine> graphLines = navLines(match.navGraph());
            lines.insert(lines.end(), graphLines.begin(), graphLines.end());
        }
    }
    drawView(renderer, match, hud, eye, input.keys, input.actions.isHeld(Action::Scoreboard), lines,
             width, height);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    SDL_GL_SwapWindow(window);
}

// Where the human looks at the start: as the spawn point does.
ViewAngles startView(const Match &match) {
    const PlayerState &human = match.world().state().players[kHumanSlot];
    return {.yaw = human.yaw, .pitch = human.pitch};
}

// The human hears from where the camera is.
void moveListener(Audio &audio, const Camera &camera) {
    audio.setListener(camera.eye, viewForward(camera.yaw, camera.pitch));
}

// The loop of ADR 7. It ends when the window closes or after `tickLimit` ticks.
void runLoop(SDL_Window *window, const Settings &settings, std::optional<int64_t> tickLimit,
             Match &match, Renderer &renderer, Audio &audio) {
    PlayerInput input;
    input.actions.setZoomMode(settings.zoomMode);
    input.keys = settings.keys;
    input.speedMeterOn = settings.speedMeter;
    input.fpsOn = settings.fps;
    input.view = startView(match);
    Spectator spectator(kHumanSlot);
    HudState hud;
    int64_t ticks = 0;
    int64_t frames = 0;
    double tickMs = 0.0;
    int64_t frameStartNs = nowNs();
    TickClock clock(frameStartNs);

    const auto onTick = [&](const UserCmd &cmd) {
        const int64_t startNs = nowNs();
        match.tick(cmd);
        ++ticks;
        tickMs = toMilliseconds(nowNs() - startNs);
        showTick(match, cmd.buttons, spectator, input.view, renderer, hud);
        if (roundStartView(match.world(), kHumanSlot)) {
            input.actions.endToggledZoom();
        }
        audio.tick(match.world().events(), match.world().state(), spectator.viewSlot());
    };

    while (!input.quit && (!tickLimit || ticks < *tickLimit)) {
        const int64_t previousStartNs = frameStartNs;
        frameStartNs = nowNs();

        input.sensitivity = zoomedSensitivity(match.world().state(), kHumanSlot,
                                              settings.sensitivity, settings.horizontalFov);
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            handleEvent(event, window, input);
        }
        updateCapture(window, input);

        const int64_t ticksLeft = tickLimit ? *tickLimit - ticks : kMaxTicksPerFrame;
        const int maxTicks = static_cast<int>(std::min<int64_t>(ticksLeft, kMaxTicksPerFrame));
        runFrameTicks(clock, input.actions, input.view, nowNs(), maxTicks, onTick,
                      spectator.speed());
        const FrameEye eye = frameEye(match, spectator.viewSlot(), input.view, clock.alpha(),
                                      settings.horizontalFov);
        moveListener(audio, eye.camera);

        drawFrame(window, input, match, renderer, hud, eye,
                  toMilliseconds(frameStartNs - previousStartNs), tickMs);
        ++frames;

        const int64_t waitNs = frameLimitWaitNs(nowNs() - frameStartNs, settings.frameLimit);
        SDL_DelayPrecise(static_cast<uint64_t>(waitNs));
    }
    logInfo("ticks=" + std::to_string(ticks) + " frames=" + std::to_string(frames));
    logInfo("audio: started " + std::to_string(audio.started()) + " sounds");
}

// Runs the ticks of `options` with a human who does nothing, then draws one frame off-screen and
// saves it. It reads no clock and no settings, so one seed always gives one picture. Returns the
// exit code.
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
    drawView(renderer, match, hud,
             frameEye(match, spectator.viewSlot(), view, 1.0f, kDefaultHorizontalFov),
             defaultKeyBindings(), false, {}, size.width, size.height);
    if (!target.save(file)) {
        logError("the screenshot cannot be saved: " + file);
        return 1;
    }
    logInfo("screenshot: " + file);
    return 0;
}

// Opens the window and runs the game in it. For a screenshot the window stays hidden and the
// settings are the defaults. Returns the exit code.
int runGame(const Options &options, const std::optional<std::string> &settingsDir) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return startupFailure(std::string("SDL does not start: ") + SDL_GetError());
    }
    const Settings settings =
        settingsDir && !options.screenshot ? readSettings(*settingsDir) : Settings{};

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, kDepthBits);
    const SDL_WindowFlags windowFlags =
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | (options.screenshot ? SDL_WINDOW_HIDDEN : 0);
    const ScreenSize windowSize = settings.resolution.value_or(kDefaultWindowSize);
    const WindowPtr window(
        SDL_CreateWindow(kDisplayName, windowSize.width, windowSize.height, windowFlags),
        SDL_DestroyWindow);
    if (!window) {
        return startupFailure(std::string("the window does not open: ") + SDL_GetError());
    }
    const ContextPtr context(SDL_GL_CreateContext(window.get()), SDL_GL_DestroyContext);
    if (!context) {
        return startupFailure(std::string("no OpenGL 4.1 context: ") + SDL_GetError());
    }
    if (!SDL_GL_SetSwapInterval(settings.vsync ? 1 : 0)) {
        // A driver may force vsync or refuse it. The game still runs.
        logWarn(std::string("vsync does not change: ") + SDL_GetError());
    }
    if (!loadGl(SDL_GL_GetProcAddress)) {
        return startupFailure("the OpenGL functions do not load");
    }

    const std::optional<std::string> assetFolder = findAssetDir();
    if (!assetFolder) {
        return startupFailure(noAssetDir());
    }
    const std::string &assetDir = *assetFolder;
    const uint64_t seed = matchSeed(options);
    Match match;
    if (const MatchStart start = match.start(options, assetDir, seed); !start.ok) {
        return startupFailure(start.message);
    }
    Renderer renderer;
    if (const RendererStart start = renderer.init(match.world().map(), assetDir); !start.ok) {
        return startupFailure(start.message);
    }
    if (options.screenshot && options.size) {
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
    runLoop(window.get(), settings, options.ticks, match, renderer, audio);

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    return 0;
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
    const std::optional<std::string> settingsDir = findSettingsDir();
    if (settingsDir) {
        openLogFile(*settingsDir);
    }
    logInfo(kDisplayName);

    std::vector<std::string_view> args;
    for (int index = 1; index < argc; ++index) {
        args.emplace_back(argv[index]);
    }
    const ParseResult parsed = parseArgs(args);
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
