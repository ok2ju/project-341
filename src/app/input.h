#pragma once

#include "sim/user_cmd.h"
#include "sim/view.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace p341 {

// The actions of PLAN 4 with a key binding. The last three change nothing in a UserCmd: `app` acts
// on them itself.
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
    Scoreboard,
    Pause,
    DebugOverlay,
};
inline constexpr int kActionCount = 18;

enum class MouseButton : uint8_t { Left, Right, Middle, X1, X2 };

// Hold: zoomed while the key is held. Toggle: each press switches the zoom.
enum class ZoomMode : uint8_t { Hold, Toggle };

// An input is a key or a mouse button, named by a text. A mouse button is "Left mouse",
// "Right mouse", "Middle mouse", "Mouse 4" (X1) or "Mouse 5" (X2). A key is named as
// SDL_GetScancodeName names it.
std::string_view mouseButtonName(MouseButton button);

// The exact spelling of an input that `text` names in any case. Empty for an unknown input.
std::optional<std::string> inputName(std::string_view text);

// Each action has one input, and no two actions have the same one.
struct KeyBindings {
    std::array<std::string, kActionCount> inputs; // the index is the value of Action
    bool operator==(const KeyBindings &) const = default;
};

// The default keys of PLAN 4.
KeyBindings defaultKeyBindings();

// The action of an input in its exact spelling. Empty when no action has it.
std::optional<Action> boundAction(const KeyBindings &bindings, std::string_view input);

// Gives `action` the input that `input` names in any case. Returns false and changes nothing for an
// unknown input and for an input of another action.
bool bindAction(KeyBindings &bindings, Action action, std::string_view input);

// The default bindings of the actions of a UserCmd. Empty for every other key and button.
std::optional<Action> actionForKey(std::string_view scancodeName);
std::optional<Action> actionForMouseButton(MouseButton button);

inline constexpr float kMouseDegreesPerCount = 0.022f;
inline constexpr float kDefaultSensitivity = 3.0f;

// Turns the view by one relative mouse motion. Positive `xrel` is right and lowers yaw. Positive
// `yrel` is toward the user and lowers pitch. Yaw is not wrapped.
ViewAngles applyMouse(ViewAngles view, float xrel, float yrel, float sensitivity);

// The held actions, and the presses since the last command.
class InputState {
  public:
    void press(Action action);
    void release(Action action);
    // True from the press of the action to its release, in both zoom modes.
    bool isHeld(Action action) const;

    void setZoomMode(ZoomMode mode); // also ends a toggled zoom
    void endToggledZoom();           // does nothing in the mode Hold

    // Releases the actions on a mouse button and ends a toggled zoom. `app` calls it when the mouse
    // is released, because the button-up event can then come late or never.
    void releaseMouseButtons(const KeyBindings &bindings);

    // Builds the command of one tick and clears the latched presses. An action that was pressed and
    // released since the last command still counts as pressed in this one.
    UserCmd buildCmd(ViewAngles view);

  private:
    uint32_t held = 0;    // one bit per Action
    uint32_t latched = 0; // one bit per Action
    uint8_t weapon = 0;   // the slot of the newest weapon press, 0 = none
    ZoomMode zoomMode = ZoomMode::Hold;
    bool toggledZoom = false; // the zoom is on in the mode Toggle
};

// True when the game owns the mouse: relative mode on, motion turns the view, buttons act.
bool mouseCaptured(bool overlayOpen, bool hasFocus, bool inMenuOrPause);

} // namespace p341
