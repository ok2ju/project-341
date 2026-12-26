#pragma once

#include "sim/user_cmd.h"

#include <cstdint>
#include <optional>
#include <string_view>

namespace p341 {

// The actions of PLAN 4 that end up in a UserCmd.
enum class Action : uint8_t {
    MoveForward,
    MoveBack,
    MoveLeft,
    MoveRight,
    Jump,
    Crouch,
    Walk,
    Fire,
    Reload,
    Zoom,
    WeaponBase,
    WeaponSignature,
    SkillMovement,
    SkillControl,
    SkillProtect,
};

enum class MouseButton : uint8_t { Left, Right };

// The default bindings of PLAN 4. A key is named as SDL_GetScancodeName names it. Empty when the
// key has no action.
std::optional<Action> actionForKey(std::string_view scancodeName);
std::optional<Action> actionForMouseButton(MouseButton button);

struct ViewAngles { // degrees
    float yaw;
    float pitch;
};

inline constexpr float kMouseDegreesPerCount = 0.022f;
inline constexpr float kDefaultSensitivity = 3.0f;
inline constexpr float kMaxPitch = 89.0f;

// Turns the view by one relative mouse motion. Positive `xrel` is right and lowers yaw. Positive
// `yrel` is toward the user and lowers pitch. Yaw is not wrapped.
ViewAngles applyMouse(ViewAngles view, float xrel, float yrel, float sensitivity);

// The held actions, and the presses since the last command.
class InputState {
  public:
    void press(Action action);
    void release(Action action);
    // Releases the mouse button actions. `app` calls it when the mouse is released: it ignores the
    // button-up events from then on, so a held button would stay held.
    void releaseMouseButtons();

    // Builds the command of one tick and clears the latched presses. An action that was pressed and
    // released since the last command still counts as pressed in this one.
    UserCmd buildCmd(ViewAngles view);

  private:
    uint32_t held = 0;    // one bit per Action
    uint32_t latched = 0; // one bit per Action
    uint8_t weapon = 0;   // the slot of the newest weapon press, 0 = none
};

// True when the game owns the mouse: relative mode on, motion turns the view, buttons act.
bool mouseCaptured(bool overlayOpen, bool hasFocus, bool inMenuOrPause);

} // namespace p341
