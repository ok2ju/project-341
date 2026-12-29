#include <doctest/doctest.h>

#include "loadout.h"

#include "acceptance/T15-hud/huds.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace huds;
using loadout::kShooter;
using loadout::kTarget;

// Criterion R13 (PLAN 10 "HUD"), and the worries "the HUD shows the new weapon before it is in
// hand" and "the spread of the crosshair stays that of the base weapon". The view slot is the
// player of the row, and the other player has other numbers.
TEST_CASE(
    "hud: the ammunition and the crosshair are those of the weapon in hand (table: 4 hands on "
    "2 view slots)") {
    struct Row {
        std::string name;
        std::uint8_t inHand;
        std::uint8_t pending;
        std::string ammo;
    };
    const std::vector<Row> rows = {
        {"slot 1", kBaseSlot, 0, "17"},
        {"slot 2", kSignatureSlot, 0, "3 / 8"},
        {"slot 1 and a switch to slot 2", kBaseSlot, kSignatureSlot, "17"},
        {"slot 2 and a switch to slot 1", kSignatureSlot, kBaseSlot, "3 / 8"},
    };
    const std::uint8_t character = loadout::mast();
    const MatchConfig config = loadout::configOf(character, character);
    for (const int viewSlot : {kShooter, kTarget}) {
        CAPTURE(viewSlot);
        for (const Row &row : rows) {
            CAPTURE(row.name);
            WorldState state = loadedState(config);
            state.phase = MatchPhase::Playing;
            PlayerState &player = scene::playerOf(state, viewSlot);
            player.magazine = {17, 3};
            player.reserve = {kInfiniteReserve, 8};
            player.weaponSlot = row.inHand;
            player.pendingSlot = row.pending;
            player.switchTimer = row.pending == 0 ? 0 : 1;

            const HudLayout layout = layoutOf(state, config, viewSlot, kDesignSize);
            CHECK(textsOf(layout, HudElement::Ammo) == row.ammo);
            const float gap =
                crosshairGap(loadout::rowOf(character, row.inHand).spreadStill,
                             kDefaultHorizontalFov, kDesignSize.width, kDesignSize.height);
            const std::optional<CrosshairGaps> gaps = crosshairGaps(layout, kDesignSize);
            const std::string shown = text(gaps);
            CAPTURE(shown);
            CAPTURE(gap);
            CHECK(hasGap(gaps, gap));
        }
    }
}
