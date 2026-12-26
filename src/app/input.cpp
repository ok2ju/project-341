#include "app/input.h"

#include <algorithm>
#include <iterator>

namespace p341 {

namespace {

struct KeyBinding {
    std::string_view key; // an SDL scancode name
    Action action;
};

// PLAN 4, "Default keys".
constexpr KeyBinding kDefaultKeys[] = {
    {.key = "W", .action = Action::MoveForward},   {.key = "S", .action = Action::MoveBack},
    {.key = "A", .action = Action::MoveLeft},      {.key = "D", .action = Action::MoveRight},
    {.key = "Space", .action = Action::Jump},      {.key = "Left Ctrl", .action = Action::Crouch},
    {.key = "Left Shift", .action = Action::Walk}, {.key = "R", .action = Action::Reload},
    {.key = "1", .action = Action::WeaponBase},    {.key = "2", .action = Action::WeaponSignature},
    {.key = "Q", .action = Action::SkillMovement}, {.key = "E", .action = Action::SkillControl},
    {.key = "F", .action = Action::SkillProtect},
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

} // namespace

std::optional<Action> actionForKey(std::string_view scancodeName) {
    const auto *const binding = std::ranges::find(kDefaultKeys, scancodeName, &KeyBinding::key);
    if (binding == std::end(kDefaultKeys)) {
        return std::nullopt;
    }
    return binding->action;
}

std::optional<Action> actionForMouseButton(MouseButton button) {
    switch (button) {
    case MouseButton::Left:
        return Action::Fire;
    case MouseButton::Right:
        return Action::Zoom;
    }
    return std::nullopt;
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
    latched |= bitOf(action);
    if (action == Action::WeaponBase) {
        weapon = 1;
    } else if (action == Action::WeaponSignature) {
        weapon = 2;
    }
}

void InputState::release(Action action) { held &= ~bitOf(action); }

void InputState::releaseMouseButtons() {
    release(Action::Fire);
    release(Action::Zoom);
}

UserCmd InputState::buildCmd(ViewAngles view) {
    const uint32_t active = held | latched;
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
