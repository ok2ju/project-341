#include <doctest/doctest.h>

#include "app/input.h"
#include "sim/user_cmd.h"

#include <cstdint>
#include <vector>

using namespace p341;

namespace {

const ViewAngles kLevelView{0.0f, 0.0f};

// The weapon slot of the next command, as a number.
int nextWeapon(InputState &input) { return input.buildCmd(kLevelView).weapon; }

} // namespace

// Criterion 7. The bit numbers are those of ADR 6.3.
TEST_CASE("input: each button action sets exactly its bit while held and no bit after release") {
    struct Row {
        const char *name;
        Action action;
        int bit;
    };
    const std::vector<Row> rows = {
        {"Fire", Action::Fire, 0},
        {"Jump", Action::Jump, 1},
        {"Crouch", Action::Crouch, 2},
        {"Walk", Action::Walk, 3},
        {"Reload", Action::Reload, 4},
        {"Zoom", Action::Zoom, 5},
        {"SkillMovement", Action::SkillMovement, 6},
        {"SkillControl", Action::SkillControl, 7},
        {"SkillProtect", Action::SkillProtect, 8},
    };

    for (const Row &row : rows) {
        CAPTURE(row.name);
        const uint16_t expected = static_cast<uint16_t>(1U << row.bit);
        InputState input;

        input.press(row.action);
        CHECK(input.buildCmd(kLevelView).buttons == expected);
        CHECK(input.buildCmd(kLevelView).buttons == expected);
        CHECK(input.buildCmd(kLevelView).buttons == expected);

        input.release(row.action);
        CHECK(input.buildCmd(kLevelView).buttons == 0);
    }
}

// Criterion 9.
TEST_CASE("input: forward and right follow the four move actions") {
    struct Row {
        const char *name;
        std::vector<Action> held;
        float forward;
        float right;
    };
    const std::vector<Row> rows = {
        {"none", {}, 0.0f, 0.0f},
        {"forward", {Action::MoveForward}, 1.0f, 0.0f},
        {"back", {Action::MoveBack}, -1.0f, 0.0f},
        {"forward and back", {Action::MoveForward, Action::MoveBack}, 0.0f, 0.0f},
        {"right", {Action::MoveRight}, 0.0f, 1.0f},
        {"left", {Action::MoveLeft}, 0.0f, -1.0f},
        {"right and left", {Action::MoveRight, Action::MoveLeft}, 0.0f, 0.0f},
        {"forward and left", {Action::MoveForward, Action::MoveLeft}, 1.0f, -1.0f},
    };

    for (const Row &row : rows) {
        CAPTURE(row.name);
        InputState input;
        for (const Action action : row.held) {
            input.press(action);
        }

        const UserCmd cmd = input.buildCmd(kLevelView);

        CHECK(cmd.forward == row.forward);
        CHECK(cmd.right == row.right);
        CHECK(cmd.buttons == 0);
    }
}

// Criterion 10. The key stays held: `weapon` reports the press, not the level.
TEST_CASE("input: a weapon key gives its slot in the next command only") {
    InputState input;
    CHECK(nextWeapon(input) == 0);

    input.press(Action::WeaponBase);
    CHECK(nextWeapon(input) == 1);
    CHECK(nextWeapon(input) == 0);

    input.press(Action::WeaponSignature);
    CHECK(nextWeapon(input) == 2);
    CHECK(nextWeapon(input) == 0);
}

// Criterion 11. The names are those of SDL_GetScancodeName.
TEST_CASE("input: the default keys and mouse buttons give their actions") {
    struct Row {
        const char *key;
        Action action;
    };
    const std::vector<Row> rows = {
        {"W", Action::MoveForward},     {"S", Action::MoveBack},      {"A", Action::MoveLeft},
        {"D", Action::MoveRight},       {"Space", Action::Jump},      {"Left Ctrl", Action::Crouch},
        {"Left Shift", Action::Walk},   {"R", Action::Reload},        {"1", Action::WeaponBase},
        {"2", Action::WeaponSignature}, {"Q", Action::SkillMovement}, {"E", Action::SkillControl},
        {"F", Action::SkillProtect},
    };

    for (const Row &row : rows) {
        CAPTURE(row.key);
        CHECK(actionForKey(row.key) == row.action);
    }
    CHECK_FALSE(actionForKey("Tab").has_value());

    CHECK(actionForMouseButton(MouseButton::Left) == Action::Fire);
    CHECK(actionForMouseButton(MouseButton::Right) == Action::Zoom);
}

// Criterion 12. PLAN 4: degrees = counts × sensitivity × 0.022, so 100 counts at 3.0 turn 6.6.
TEST_CASE("input: the mouse turns the view and the pitch stops at kMaxPitch") {
    const float sensitivity = 3.0f;
    const ViewAngles start{10.0f, 5.0f};

    const ViewAngles right = applyMouse(start, 100.0f, 0.0f, sensitivity);
    CHECK(right.yaw == doctest::Approx(3.4));
    CHECK(right.pitch == 5.0f);

    const ViewAngles away = applyMouse(start, 0.0f, -100.0f, sensitivity);
    CHECK(away.yaw == 10.0f);
    CHECK(away.pitch == doctest::Approx(11.6));

    CHECK(applyMouse(start, 0.0f, -100000.0f, sensitivity).pitch == kMaxPitch);
    CHECK(applyMouse(start, 0.0f, 100000.0f, sensitivity).pitch == -kMaxPitch);

    InputState input;
    const UserCmd cmd = input.buildCmd(ViewAngles{12.5f, -30.25f});
    CHECK(cmd.yaw == 12.5f);
    CHECK(cmd.pitch == -30.25f);
}

// Criterion 13.
TEST_CASE("input: the mouse is captured only with the overlay closed and focus and no menu") {
    struct Row {
        bool overlayOpen;
        bool hasFocus;
        bool inMenuOrPause;
        bool captured;
    };
    const std::vector<Row> rows = {
        {false, false, false, false}, {false, false, true, false}, {false, true, false, true},
        {false, true, true, false},   {true, false, false, false}, {true, false, true, false},
        {true, true, false, false},   {true, true, true, false},
    };

    for (const Row &row : rows) {
        CAPTURE(row.overlayOpen);
        CAPTURE(row.hasFocus);
        CAPTURE(row.inMenuOrPause);
        CHECK(mouseCaptured(row.overlayOpen, row.hasFocus, row.inMenuOrPause) == row.captured);
    }
}
