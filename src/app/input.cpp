#include "app/input.h"

#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <span>
#include <utility>

namespace p341 {

namespace {

// What a player can bind (PLAN 4), in the order of Action.
struct DefaultInput {
    Action action;
    std::string_view input;
};

constexpr DefaultInput kDefaultInputs[] = {
    {.action = Action::MoveForward, .input = "W"},
    {.action = Action::MoveBack, .input = "S"},
    {.action = Action::MoveLeft, .input = "A"},
    {.action = Action::MoveRight, .input = "D"},
    {.action = Action::Jump, .input = "Space"},
    {.action = Action::Crouch, .input = "Left Ctrl"},
    {.action = Action::Walk, .input = "Left Shift"},
    {.action = Action::Fire, .input = "Left mouse"},
    {.action = Action::Reload, .input = "R"},
    {.action = Action::Zoom, .input = "Right mouse"},
    {.action = Action::WeaponBase, .input = "1"},
    {.action = Action::WeaponSignature, .input = "2"},
    {.action = Action::SkillMovement, .input = "Q"},
    {.action = Action::SkillControl, .input = "E"},
    {.action = Action::SkillProtect, .input = "F"},
    {.action = Action::Scoreboard, .input = "Tab"},
    {.action = Action::Pause, .input = "Escape"},
    {.action = Action::DebugOverlay, .input = "F1"},
};
static_assert(std::size(kDefaultInputs) == kActionCount);

constexpr MouseButton kMouseButtons[] = {
    MouseButton::Left, MouseButton::Right, MouseButton::Middle, MouseButton::X1, MouseButton::X2,
};

struct ButtonBit {
    Action action;
    uint16_t button;
};

constexpr ButtonBit kButtonBits[] = {
    {.action = Action::Fire, .button = kButtonFire},
    {.action = Action::Jump, .button = kButtonJump},
    {.action = Action::Crouch, .button = kButtonCrouch},
    {.action = Action::Walk, .button = kButtonWalk},
    {.action = Action::Reload, .button = kButtonReload},
    {.action = Action::Zoom, .button = kButtonZoom},
    {.action = Action::SkillMovement, .button = kButtonSkillMovement},
    {.action = Action::SkillControl, .button = kButtonSkillControl},
    {.action = Action::SkillProtect, .button = kButtonSkillProtect},
};

constexpr uint32_t bitOf(Action action) { return 1U << static_cast<uint32_t>(action); }

constexpr std::size_t indexOf(Action action) { return static_cast<std::size_t>(action); }

// True for an action that ends up in a UserCmd.
constexpr bool isInUserCmd(Action action) {
    return action != Action::Scoreboard && action != Action::Pause &&
           action != Action::DebugOverlay;
}

// True for the exact name of a mouse button.
bool isMouseButton(std::string_view input) {
    return std::ranges::find(kMouseButtons, input, mouseButtonName) != std::end(kMouseButtons);
}

// The default action of an exact input name. Empty when it is not in a UserCmd.
std::optional<Action> defaultCmdAction(std::string_view input) {
    const auto *const row = std::ranges::find(kDefaultInputs, input, &DefaultInput::input);
    if (row == std::end(kDefaultInputs) || !isInUserCmd(row->action)) {
        return std::nullopt;
    }
    return row->action;
}

} // namespace

std::string_view mouseButtonName(MouseButton button) {
    switch (button) {
    case MouseButton::Left:
        return "Left mouse";
    case MouseButton::Right:
        return "Right mouse";
    case MouseButton::Middle:
        return "Middle mouse";
    case MouseButton::X1:
        return "Mouse 4";
    case MouseButton::X2:
        return "Mouse 5";
    }
    return {};
}

std::optional<std::string> inputName(std::string_view text) {
    const std::string name(text); // SDL needs the zero at the end
    for (const MouseButton button : kMouseButtons) {
        std::string buttonName(mouseButtonName(button));
        if (SDL_strcasecmp(name.c_str(), buttonName.c_str()) == 0) {
            return buttonName;
        }
    }
    const SDL_Scancode scancode = SDL_GetScancodeFromName(name.c_str());
    if (scancode == SDL_SCANCODE_UNKNOWN) {
        return std::nullopt;
    }
    return SDL_GetScancodeName(scancode);
}

KeyBindings defaultKeyBindings() {
    KeyBindings bindings;
    for (const DefaultInput &row : kDefaultInputs) {
        bindings.inputs.at(indexOf(row.action)) = row.input;
    }
    return bindings;
}

std::optional<Action> boundAction(const KeyBindings &bindings, std::string_view input) {
    const std::span<const std::string> inputs = bindings.inputs;
    const auto place = std::ranges::find(inputs, input);
    if (place == inputs.end()) {
        return std::nullopt;
    }
    return static_cast<Action>(place - inputs.begin());
}

bool bindAction(KeyBindings &bindings, Action action, std::string_view input) {
    std::optional<std::string> name = inputName(input);
    if (!name || boundAction(bindings, *name).value_or(action) != action) {
        return false;
    }
    bindings.inputs.at(indexOf(action)) = *std::move(name);
    return true;
}

std::optional<Action> actionForKey(std::string_view scancodeName) {
    if (isMouseButton(scancodeName)) {
        return std::nullopt;
    }
    return defaultCmdAction(scancodeName);
}

std::optional<Action> actionForMouseButton(MouseButton button) {
    return defaultCmdAction(mouseButtonName(button));
}

ViewAngles applyMouse(ViewAngles view, float xrel, float yrel, float sensitivity) {
    const float degreesPerCount = sensitivity * kMouseDegreesPerCount;
    return {
        .yaw = view.yaw - (xrel * degreesPerCount),
        .pitch = std::clamp(view.pitch - (yrel * degreesPerCount), -kMaxPitch, kMaxPitch),
    };
}

void InputState::press(Action action) {
    held |= bitOf(action);
    if (action == Action::Zoom && zoomMode == ZoomMode::Toggle) {
        toggledZoom = !toggledZoom; // it stays until the next command, so it needs no latch
        return;
    }
    latched |= bitOf(action);
    if (action == Action::WeaponBase) {
        weapon = 1;
        endToggledZoom();
    } else if (action == Action::WeaponSignature) {
        weapon = 2;
        endToggledZoom();
    }
}

void InputState::release(Action action) { held &= ~bitOf(action); }

bool InputState::isHeld(Action action) const { return (held & bitOf(action)) != 0; }

void InputState::setZoomMode(ZoomMode mode) {
    zoomMode = mode;
    endToggledZoom();
}

void InputState::endToggledZoom() { toggledZoom = false; }

void InputState::releaseMouseButtons(const KeyBindings &bindings) {
    for (const MouseButton button : kMouseButtons) {
        if (const std::optional<Action> action = boundAction(bindings, mouseButtonName(button))) {
            release(*action);
        }
    }
    endToggledZoom();
}

UserCmd InputState::buildCmd(ViewAngles view) {
    uint32_t active = held | latched;
    if (zoomMode == ZoomMode::Toggle) {
        active &= ~bitOf(Action::Zoom); // the key alone does not zoom
        active |= toggledZoom ? bitOf(Action::Zoom) : 0U;
    }
    // 1 with only `positive` active, -1 with only `negative` active, otherwise 0.
    const auto axis = [active](Action positive, Action negative) {
        const float up = (active & bitOf(positive)) != 0 ? 1.0f : 0.0f;
        const float down = (active & bitOf(negative)) != 0 ? 1.0f : 0.0f;
        return up - down;
    };

    UserCmd cmd{};
    cmd.yaw = view.yaw;
    cmd.pitch = view.pitch;
    cmd.forward = axis(Action::MoveForward, Action::MoveBack);
    cmd.right = axis(Action::MoveRight, Action::MoveLeft);
    for (const ButtonBit &bit : kButtonBits) {
        if ((active & bitOf(bit.action)) != 0) {
            cmd.buttons = static_cast<uint16_t>(cmd.buttons | bit.button);
        }
    }
    cmd.weapon = weapon;

    latched = 0;
    weapon = 0;
    return cmd;
}

bool mouseCaptured(bool overlayOpen, bool hasFocus, bool inMenuOrPause) {
    return hasFocus && !overlayOpen && !inMenuOrPause;
}

} // namespace p341
