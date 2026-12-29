#include <doctest/doctest.h>

#include "loadout.h"

#include "acceptance/T16-sound/cues.h"

#include <optional>
#include <vector>

using namespace p341;
using namespace cues;

// Criterion R14 (ADR 6.7, night choice 10), and the worry "the switch of an enemy plays without a
// position". `eventOf` fills each field of the event, and `kPos` differs from the origin of both
// players.
TEST_CASE("sound: a switch is plain for the view slot and positional at the event for another slot "
          "(table: 4 rows)") {
    struct Row {
        int player;
        int viewSlot;
        std::optional<SoundCue> cue;
    };
    const std::vector<Row> rows = {
        {kSlot0, kSlot0, plain(SoundId::WeaponSwitch)},
        {kSlot5, kSlot5, plain(SoundId::WeaponSwitch)},
        {kSlot5, kSlot0, at(SoundId::WeaponSwitch, kPos)},
        {kSlot0, kSlot5, at(SoundId::WeaponSwitch, kPos)},
    };
    const WorldState state = placedState();
    const int weapon = loadout::weaponOf(loadout::mast(), kSignatureSlot);
    for (const Row &row : rows) {
        CAPTURE(row.player);
        CAPTURE(row.viewSlot);
        checkCue(soundCue(eventOf(EventType::WeaponSwitch, row.player, kNone, weapon), state,
                          row.viewSlot),
                 row.cue);
    }
}
