#include "settings_files.h"

#include "sim/user_cmd.h"

#include <functional>
#include <string>
#include <vector>

using namespace p341;
using namespace settingsfiles;

namespace {

const ViewAngles kLevelView{12.5f, -30.25f};

void click(InputState &input, Action action) {
    input.press(action);
    input.release(action);
}

bool nextZoom(InputState &input) { return (input.buildCmd(kLevelView).buttons & kButtonZoom) != 0; }

InputState toggleInput() {
    InputState input;
    input.setZoomMode(ZoomMode::Toggle);
    return input;
}

std::string text(const UserCmd &cmd) {
    return std::to_string(cmd.yaw) + " " + std::to_string(cmd.pitch) + " " +
           std::to_string(cmd.forward) + " " + std::to_string(cmd.right) + " " +
           std::to_string(cmd.buttons) + " " + std::to_string(cmd.weapon);
}

} // namespace

// Criterion R6. The start is `Hold`, and `Hold` works as before T37: a weapon key and the end of a
// toggled zoom do not touch a held key.
TEST_CASE("zoom mode: hold zooms while the key is held and a fast click zooms for one command") {
    for (const bool isSet : {false, true}) {
        CAPTURE(isSet);
        InputState input;
        if (isSet) {
            input.setZoomMode(ZoomMode::Hold);
        }
        CHECK_FALSE(nextZoom(input));

        input.press(Action::Zoom);
        CHECK(nextZoom(input));
        CHECK(nextZoom(input));
        input.press(Action::WeaponSignature);
        CHECK(nextZoom(input));
        input.endToggledZoom();
        CHECK(nextZoom(input));
        input.release(Action::Zoom);
        CHECK_FALSE(nextZoom(input));

        click(input, Action::Zoom);
        CHECK(nextZoom(input));
        CHECK_FALSE(nextZoom(input));
    }
}

// Criterion R6, and the worries "misses a fast click" and "holding the zoom key flickers".
TEST_CASE("zoom mode: toggle changes on each press and not on a release or while the key is held") {
    InputState input = toggleInput();
    CHECK_FALSE(nextZoom(input));

    // Slow presses. The key is down for five commands and up for five.
    for (const bool isOn : {true, false, true, false}) {
        CAPTURE(isOn);
        input.press(Action::Zoom);
        for (int i = 0; i < 5; ++i) {
            CHECK(nextZoom(input) == isOn);
        }
        CHECK(input.isHeld(Action::Zoom)); // the key, not the zoom
        input.release(Action::Zoom);
        CHECK_FALSE(input.isHeld(Action::Zoom));
        for (int i = 0; i < 5; ++i) {
            CHECK(nextZoom(input) == isOn);
        }
    }

    // Press and release between two commands.
    for (const bool isOn : {true, false, true, false}) {
        CAPTURE(isOn);
        click(input, Action::Zoom);
        CHECK(nextZoom(input) == isOn);
        CHECK(nextZoom(input) == isOn);
    }
}

// Criterion R6, and the worry "the toggled zoom stays on after a weapon change". After the end the
// next press zooms again, so nothing stays of the old state.
TEST_CASE("zoom mode: a toggled zoom ends by a weapon key and the release of the mouse and a round "
          "start and a new mode (table: 7 ends)") {
    KeyBindings keyboard = defaultKeyBindings();
    inputOf(keyboard, Action::Zoom) = "G";
    struct Row {
        std::string name;
        std::function<void(InputState &)> end;
        int weapon = 0; // of the next command
    };
    const std::vector<Row> rows = {
        {"WeaponBase", [](InputState &i) { click(i, Action::WeaponBase); }, 1},
        {"WeaponSignature", [](InputState &i) { click(i, Action::WeaponSignature); }, 2},
        {"releaseMouseButtons", [](InputState &i) { i.releaseMouseButtons(defaultKeyBindings()); }},
        {"releaseMouseButtons with the zoom on a key",
         [&keyboard](InputState &i) { i.releaseMouseButtons(keyboard); }},
        {"endToggledZoom", [](InputState &i) { i.endToggledZoom(); }},
        {"setZoomMode Hold", [](InputState &i) { i.setZoomMode(ZoomMode::Hold); }},
        {"setZoomMode Toggle", [](InputState &i) { i.setZoomMode(ZoomMode::Toggle); }},
    };

    for (const Row &row : rows) {
        CAPTURE(row.name);
        for (const bool isKeyDown : {false, true}) {
            CAPTURE(isKeyDown);
            if (isKeyDown && row.name == "setZoomMode Hold") {
                continue; // a key that is down zooms in this mode
            }
            InputState input = toggleInput();
            input.press(Action::Zoom);
            if (!isKeyDown) {
                input.release(Action::Zoom);
            }
            REQUIRE(nextZoom(input));

            row.end(input);

            const UserCmd cmd = input.buildCmd(kLevelView);
            CHECK(int{cmd.buttons} == 0);
            CHECK(int{cmd.weapon} == row.weapon);
            input.release(Action::Zoom);
            CHECK_FALSE(nextZoom(input));

            input.setZoomMode(ZoomMode::Toggle);
            click(input, Action::Zoom);
            CHECK(nextZoom(input));
            CHECK(nextZoom(input));
        }

        // The zoom is off already: the end does not turn it on.
        InputState off = toggleInput();
        row.end(off);
        CHECK_FALSE(nextZoom(off));
    }
}

// Criterion R7, and the worry "an action on a mouse button stays held when the mouse is released
// and one on a key is released" (decision 184).
TEST_CASE("mouse release: it releases each action on a mouse button and no action on a key") {
    // Each of the five buttons has another action than by default, and Fire and Zoom are on keys.
    KeyBindings keys = defaultKeyBindings();
    inputOf(keys, Action::Fire) = "G";
    inputOf(keys, Action::Zoom) = "H";
    inputOf(keys, Action::Jump) = "Mouse 4";
    inputOf(keys, Action::Reload) = "Mouse 5";
    inputOf(keys, Action::Scoreboard) = "Middle mouse";
    inputOf(keys, Action::MoveForward) = "Left mouse";
    inputOf(keys, Action::Crouch) = "Right mouse";

    InputState input;
    for (const ActionRow &row : actionRows()) {
        input.press(row.action);
    }
    input.buildCmd(kLevelView); // the latched presses are gone

    input.releaseMouseButtons(keys);

    for (const ActionRow &row : actionRows()) {
        CAPTURE(row.name);
        const std::string &name = inputOf(keys, row.action);
        const bool isOnMouse = name.ends_with(" mouse") || name.starts_with("Mouse ");
        CHECK(input.isHeld(row.action) == !isOnMouse);
    }
    const UserCmd cmd = input.buildCmd(kLevelView);
    CHECK(int{cmd.buttons} == int{kButtonFire | kButtonWalk | kButtonZoom | kButtonSkillMovement |
                                  kButtonSkillControl | kButtonSkillProtect});
    CHECK(cmd.forward == -1.0f); // only MoveBack is left
    CHECK(cmd.right == 0.0f);

    // With the default bindings it is as before T37.
    InputState normal;
    normal.press(Action::Fire);
    normal.press(Action::Zoom);
    normal.press(Action::Jump);
    normal.buildCmd(kLevelView);
    normal.releaseMouseButtons(defaultKeyBindings());
    CHECK(int{normal.buildCmd(kLevelView).buttons} == int{kButtonJump});
}

// Criterion R7, and the worry "the scoreboard key reaches the command".
TEST_CASE("held actions: isHeld follows each action and the scoreboard and pause and debug overlay "
          "change nothing in the command") {
    for (const ActionRow &row : actionRows()) {
        CAPTURE(row.name);
        InputState input;
        CHECK_FALSE(input.isHeld(row.action));
        input.press(row.action);
        CHECK(input.isHeld(row.action));
        input.buildCmd(kLevelView);
        CHECK(input.isHeld(row.action));
        for (const ActionRow &other : actionRows()) {
            CHECK((other.action == row.action || !input.isHeld(other.action)));
        }
        input.release(row.action);
        CHECK_FALSE(input.isHeld(row.action));
    }

    for (const Action action : {Action::Scoreboard, Action::Pause, Action::DebugOverlay}) {
        CAPTURE(static_cast<int>(action));
        InputState without;
        without.press(Action::MoveForward);
        without.press(Action::Fire);
        InputState with = without;
        with.press(action);
        CHECK(text(with.buildCmd(kLevelView)) == text(without.buildCmd(kLevelView)));
        with.release(action);
        CHECK(text(with.buildCmd(kLevelView)) == text(without.buildCmd(kLevelView)));
    }
}
