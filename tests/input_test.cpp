#include <doctest/doctest.h>

#include "app/input.h"
#include "sim/user_cmd.h"

using namespace p341;

namespace {

const ViewAngles kLevelView{0.0f, 0.0f};

} // namespace

// Decision 184: a button that is held when the mouse is released does not stay held.
TEST_CASE("input: releasing the mouse releases fire and zoom and keeps the keys") {
    InputState input;
    input.press(Action::Fire);
    input.press(Action::Zoom);
    input.press(Action::Jump);
    CHECK(input.buildCmd(kLevelView).buttons == (kButtonFire | kButtonZoom | kButtonJump));

    input.releaseMouseButtons(defaultKeyBindings());

    CHECK(input.buildCmd(kLevelView).buttons == kButtonJump);
}

TEST_CASE("input: the newest of two weapon presses wins") {
    InputState input;

    input.press(Action::WeaponBase);
    input.press(Action::WeaponSignature);
    CHECK(input.buildCmd(kLevelView).weapon == 2);

    input.press(Action::WeaponSignature);
    input.press(Action::WeaponBase);
    CHECK(input.buildCmd(kLevelView).weapon == 1);
}
