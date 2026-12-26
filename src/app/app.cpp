#include "app/app.h"

#include "app/input.h"
#include "app/loop.h"
#include "app/options.h"
#include "core/log.h"
#include "core/names.h"
#include "render/gl.h"
#include "ui/debug_overlay.h"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl3.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace p341 {

namespace {

// The window until T37 adds the settings.
constexpr int kWindowWidth = 1280;
constexpr int kWindowHeight = 720;

constexpr double kNanosecondsPerMillisecond = 1e6;

using WindowPtr = std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)>;
using ContextPtr = std::unique_ptr<SDL_GLContextState, decltype(&SDL_GL_DestroyContext)>;

// What the player does with the window. handleEvent and updateCapture change it.
struct PlayerInput {
    InputState actions;
    ViewAngles view{};
    bool overlayOpen = false;
    bool captured = false;      // the mouse is in relative mode
    bool captureFailed = false; // the last change of `captured` failed and is logged
    bool quit = false;
};

int64_t nowNs() { return static_cast<int64_t>(SDL_GetTicksNS()); }

double toMilliseconds(int64_t ns) { return static_cast<double>(ns) / kNanosecondsPerMillisecond; }

void openLogFile() {
    // The log file sits in the settings folder (ADR 12).
    char *prefPath = SDL_GetPrefPath(kSettingsOrg, kSettingsApp);
    if (prefPath == nullptr) {
        logWarn(std::string("no settings folder, so no log file: ") + SDL_GetError());
        return;
    }
    const std::string logPath = std::string(prefPath) + kExecutableName + ".log";
    SDL_free(prefPath);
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

void toggleFullscreen(SDL_Window *window) {
    const bool isFullscreen = (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;
    if (!SDL_SetWindowFullscreen(window, !isFullscreen)) {
        logWarn(std::string("fullscreen does not change: ") + SDL_GetError());
    }
}

void handleKeyDown(const SDL_KeyboardEvent &key, SDL_Window *window, PlayerInput &input) {
    if (key.repeat) {
        return;
    }
    if (key.scancode == SDL_SCANCODE_F1) {
        input.overlayOpen = !input.overlayOpen;
    } else if (key.scancode == SDL_SCANCODE_RETURN && (key.mod & SDL_KMOD_ALT) != 0) {
        toggleFullscreen(window);
    } else if (const auto action = actionForKey(SDL_GetScancodeName(key.scancode))) {
        input.actions.press(*action);
    }
}

std::optional<Action> actionForSdlButton(uint8_t button) {
    switch (button) {
    case SDL_BUTTON_LEFT:
        return actionForMouseButton(MouseButton::Left);
    case SDL_BUTTON_RIGHT:
        return actionForMouseButton(MouseButton::Right);
    default:
        return std::nullopt;
    }
}

void handleMouseEvent(const SDL_Event &event, PlayerInput &input) {
    if (!input.captured) {
        return;
    }
    if (event.type == SDL_EVENT_MOUSE_MOTION) {
        input.view =
            applyMouse(input.view, event.motion.xrel, event.motion.yrel, kDefaultSensitivity);
    } else if (const auto action = actionForSdlButton(event.button.button)) {
        if (event.button.down) {
            input.actions.press(*action);
        } else {
            input.actions.release(*action);
        }
    }
}

void handleEvent(const SDL_Event &event, SDL_Window *window, PlayerInput &input) {
    switch (event.type) {
    case SDL_EVENT_QUIT:
        input.quit = true;
        break;
    case SDL_EVENT_KEY_DOWN:
        handleKeyDown(event.key, window, input);
        break;
    case SDL_EVENT_KEY_UP:
        if (const auto action = actionForKey(SDL_GetScancodeName(event.key.scancode))) {
            input.actions.release(*action);
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        handleMouseEvent(event, input);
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
        input.actions.releaseMouseButtons();
    }
}

void drawFrame(SDL_Window *window, bool overlayOpen, double frameMs, double tickMs) {
    // Dear ImGui gets a frame also with the overlay closed, so that its event queue stays empty.
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    if (overlayOpen) {
        drawDebugOverlay(frameMs, tickMs);
    }
    ImGui::Render();

    int width = 0;
    int height = 0;
    SDL_GetWindowSizeInPixels(window, &width, &height);
    clearFrame(width, height);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    SDL_GL_SwapWindow(window);
}

// The loop of ADR 7. It ends when the window closes or after `tickLimit` ticks.
void runLoop(SDL_Window *window, std::optional<int64_t> tickLimit) {
    PlayerInput input;
    int64_t ticks = 0;
    int64_t frames = 0;
    double tickMs = 0.0;
    int64_t frameStartNs = nowNs();
    TickClock clock(frameStartNs);

    // T02 has no world. The ticket that adds one calls World::tick between the two clock reads.
    const auto onTick = [&](const UserCmd & /*cmd*/) {
        const int64_t startNs = nowNs();
        ++ticks;
        tickMs = toMilliseconds(nowNs() - startNs);
    };

    while (!input.quit && (!tickLimit || ticks < *tickLimit)) {
        const int64_t previousStartNs = frameStartNs;
        frameStartNs = nowNs();

        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            handleEvent(event, window, input);
        }
        updateCapture(window, input);

        const int64_t ticksLeft = tickLimit ? *tickLimit - ticks : kMaxTicksPerFrame;
        const int maxTicks = static_cast<int>(std::min<int64_t>(ticksLeft, kMaxTicksPerFrame));
        runFrameTicks(clock, input.actions, input.view, nowNs(), maxTicks, onTick);

        drawFrame(window, input.overlayOpen, toMilliseconds(frameStartNs - previousStartNs),
                  tickMs);
        ++frames;

        const int64_t waitNs = frameLimitWaitNs(nowNs() - frameStartNs, kDefaultFrameLimit);
        SDL_DelayPrecise(static_cast<uint64_t>(waitNs));
    }
    logInfo("ticks=" + std::to_string(ticks) + " frames=" + std::to_string(frames));
}

// Opens the window and runs the game in it. Returns the exit code.
int runGame(const Options &options) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return startupFailure(std::string("SDL does not start: ") + SDL_GetError());
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
    const WindowPtr window(SDL_CreateWindow(kDisplayName, kWindowWidth, kWindowHeight,
                                            SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE),
                           SDL_DestroyWindow);
    if (!window) {
        return startupFailure(std::string("the window does not open: ") + SDL_GetError());
    }
    const ContextPtr context(SDL_GL_CreateContext(window.get()), SDL_GL_DestroyContext);
    if (!context) {
        return startupFailure(std::string("no OpenGL 4.1 context: ") + SDL_GetError());
    }
    if (!SDL_GL_SetSwapInterval(0)) {
        // A driver may force vsync. The game still runs.
        logWarn(std::string("vsync does not switch off: ") + SDL_GetError());
    }
    if (!loadGl(SDL_GL_GetProcAddress)) {
        return startupFailure("the OpenGL functions do not load");
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr; // no imgui.ini in the working directory
    if (!ImGui_ImplSDL3_InitForOpenGL(window.get(), context.get()) ||
        !ImGui_ImplOpenGL3_Init("#version 410 core")) {
        return startupFailure("Dear ImGui does not start");
    }

    runLoop(window.get(), options.ticks);

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    return 0;
}

} // namespace

int runApp(int argc, char **argv) {
    openLogFile();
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

    const int exitCode = runGame(parsed.options);
    SDL_Quit();
    return exitCode;
}

} // namespace p341
