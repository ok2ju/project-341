#include <doctest/doctest.h>

#include "signature.h"

#include "app/input.h"
#include "app/zoom.h"

#include <cstddef>
#include <string>
#include <vector>

using namespace p341;
using namespace loadout;
using namespace signature;

namespace {

constexpr int kHuman = 0;
constexpr int kMate = 1;

// A state in which slot 0 and slot 1 are Mast with the long rifle in hand.
WorldState riflemen(const Zoom &human, const Zoom &mate) {
    WorldState state{};
    for (const int slot : {kHuman, kMate}) {
        PlayerState &player = state.players[static_cast<std::size_t>(slot)];
        player.active = true;
        player.alive = true;
        player.character = mast();
        player.weaponSlot = kSignatureSlot;
        player.zoomTimer = slot == kHuman ? human.timer : mate.timer;
        player.zoomed = slot == kHuman ? human.active : mate.active;
    }
    return state;
}

struct Row {
    std::string name;
    Zoom human;
    Zoom mate;
    int slot; // the argument
    bool zoomed;
};

std::vector<Row> viewRows() {
    return {
        {"nobody is zoomed", kNoZoom, kNoZoom, kHuman, false},
        {"the human is zoomed", kZoomed, kNoZoom, kHuman, true},
        {"the human is in the zoom-in time", {1, false}, kNoZoom, kHuman, false},
        {"only the teammate is zoomed", kNoZoom, kZoomed, kHuman, false},
        {"the teammate is asked for and is zoomed", kNoZoom, kZoomed, kMate, true},
        {"the teammate is asked for and only the human is zoomed", kZoomed, kNoZoom, kMate, false},
    };
}

} // namespace

// Criterion R13 (PLAN 10 "Zoom", ADR 7), and the worries "the field of view follows the human while
// a teammate is watched", "the field of view changes in the zoom-in time" and "another zoomed
// player changes the view".
TEST_CASE("view: the field of view is zoomFov while the view slot is zoomed (table: 6 rows and 2 "
          "fields of view)") {
    const float zoomFov = longRifle().zoomFov;
    for (const Row &row : viewRows()) {
        CAPTURE(row.name);
        const WorldState state = riflemen(row.human, row.mate);
        for (const float fov : {100.0f, 120.0f}) {
            CAPTURE(fov);
            CHECK(zoomedFov(state, row.slot, fov) == (row.zoomed ? zoomFov : fov));
        }
    }
}

// Criterion R14 (PLAN 10 "Zoom"), and the worries "the sensitivity uses 100 and not the given field
// of view" and "the sensitivity is divided and not multiplied". The same motion of the mouse turns
// the view by the same factor.
TEST_CASE("view: the sensitivity is scaled by zoomFov / fov while the human is zoomed (table: 6 "
          "rows and 2 fields of view and 2 sensitivities)") {
    const float zoomFov = longRifle().zoomFov;
    for (const Row &row : viewRows()) {
        CAPTURE(row.name);
        const WorldState state = riflemen(row.human, row.mate);
        for (const float fov : {100.0f, 120.0f}) {
            CAPTURE(fov);
            for (const float sensitivity : {kDefaultSensitivity, 0.5f}) {
                CAPTURE(sensitivity);
                const float factor = row.zoomed ? zoomFov / fov : 1.0f;
                const float used = zoomedSensitivity(state, row.slot, sensitivity, fov);
                CHECK(used == doctest::Approx(sensitivity * factor));

                const ViewAngles plain = applyMouse({0.0f, 0.0f}, 100.0f, -50.0f, sensitivity);
                const ViewAngles turned = applyMouse({0.0f, 0.0f}, 100.0f, -50.0f, used);
                CHECK(turned.yaw == doctest::Approx(plain.yaw * factor));
                CHECK(turned.pitch == doctest::Approx(plain.pitch * factor));
            }
        }
    }
}
