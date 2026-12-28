#include <doctest/doctest.h>

#include "cues.h"

#include <optional>
#include <string>
#include <vector>

using namespace p341;
using namespace cues;

// Criterion R1 and the table of `soundCue` in plan.md, with the worries "the hit sound plays for a
// hit by another player or for own damage or is positional", "the death sound sits at event.pos and
// not at the origin of the victim", "an own footstep or shot is positional", "a sound of another
// slot is not positional or sits at pos2", "Freeze or MatchEnd play a signal", "a wrong param plays
// the round start" and "viewSlot 5 still follows slot 0".
//
// Every event carries `kPos` and `kPos2`. The state holds slot 0 at `kSlot0Origin` and slot 5 at
// `kSlot5Origin`. In a Damage and a Death, the first slot is the victim and the second slot is the
// attacker.
TEST_CASE("cue: each event gives the cue of its row (table: 39 rows)") {
    const WorldState state = placedState();
    const int weapon = kBaseWeapon;
    const SoundId fire = fireSound(shots::baseRow().kind);
    const int afterMatchEnd = static_cast<int>(MatchPhase::MatchEnd) + 1;

    struct Row {
        std::string name;
        GameEvent event;
        int viewSlot;
        std::optional<SoundCue> cue;
    };
    const std::vector<Row> rows = {
        // Another slot: positional at `event.pos`.
        {"Jump of slot 5", eventOf(EventType::Jump, kSlot5), kView, at(SoundId::Jump, kPos)},
        {"Land of slot 5", eventOf(EventType::Land, kSlot5), kView, at(SoundId::Land, kPos)},
        {"Footstep of slot 5", eventOf(EventType::Footstep, kSlot5), kView,
         at(SoundId::Footstep, kPos)},
        {"JumpPad of slot 5", eventOf(EventType::JumpPad, kSlot5), kView,
         at(SoundId::JumpPad, kPos)},
        {"WeaponFire of slot 5", eventOf(EventType::WeaponFire, kSlot5, kNone, weapon), kView,
         at(fire, kPos)},
        {"Jump of slot 1, a teammate", eventOf(EventType::Jump, kSlot1), kView,
         at(SoundId::Jump, kPos)},

        // The view slot itself: not positional (choice 6 of plan.md).
        {"Jump of the view slot", eventOf(EventType::Jump, kSlot0), kView, plain(SoundId::Jump)},
        {"Land of the view slot", eventOf(EventType::Land, kSlot0), kView, plain(SoundId::Land)},
        {"Footstep of the view slot", eventOf(EventType::Footstep, kSlot0), kView,
         plain(SoundId::Footstep)},
        {"JumpPad of the view slot", eventOf(EventType::JumpPad, kSlot0), kView,
         plain(SoundId::JumpPad)},
        {"WeaponFire of the view slot", eventOf(EventType::WeaponFire, kSlot0, kNone, weapon),
         kView, plain(fire)},

        // Death: at the origin of the victim in the state, not at `event.pos` (choice 7).
        {"Death of slot 5", eventOf(EventType::Death, kSlot5, kSlot0), kView,
         at(SoundId::Death, kSlot5Origin)},
        {"Death of the view slot", eventOf(EventType::Death, kSlot0, kSlot5), kView,
         plain(SoundId::Death)},
        {"Death of slot kMaxPlayers", eventOf(EventType::Death, kMaxPlayers, kSlot0), kView,
         std::nullopt},
        {"Death of slot kNone", eventOf(EventType::Death, kNone, kSlot0), kView, std::nullopt},

        // Damage: the hit sound, only for the view slot as the attacker of another slot (choice 5).
        {"Damage to slot 5 by the view slot", eventOf(EventType::Damage, kSlot5, kSlot0), kView,
         plain(SoundId::Hit)},
        {"Damage to slot 5 by slot 1", eventOf(EventType::Damage, kSlot5, kSlot1), kView,
         std::nullopt},
        {"Damage to the view slot by slot 5", eventOf(EventType::Damage, kSlot0, kSlot5), kView,
         std::nullopt},
        {"Damage to the view slot by itself", eventOf(EventType::Damage, kSlot0, kSlot0), kView,
         std::nullopt},
        {"Damage to slot 5 by no slot", eventOf(EventType::Damage, kSlot5, kNone), kView,
         std::nullopt},

        // Impact has no sound in T16 (choice 1).
        {"Impact of the view slot on slot 5", eventOf(EventType::Impact, kSlot0, kSlot5), kView,
         std::nullopt},
        {"Impact of slot 5 on the map", eventOf(EventType::Impact, kSlot5), kView, std::nullopt},

        // The signals: not positional. Freeze, MatchEnd and a param that is no phase are silent
        // (choice 3).
        {"ZoneUnlock", eventOf(EventType::ZoneUnlock, kNone), kView, plain(SoundId::ZoneUnlock)},
        {"MatchPhase Playing", phaseEvent(MatchPhase::Playing), kView, plain(SoundId::RoundStart)},
        {"MatchPhase RoundEnd", phaseEvent(MatchPhase::RoundEnd), kView, plain(SoundId::RoundEnd)},
        {"MatchPhase Freeze", phaseEvent(MatchPhase::Freeze), kView, std::nullopt},
        {"MatchPhase MatchEnd", phaseEvent(MatchPhase::MatchEnd), kView, std::nullopt},
        {"MatchPhase with the first param after MatchEnd",
         eventOf(EventType::MatchPhase, kNone, kNone, afterMatchEnd), kView, std::nullopt},
        {"MatchPhase with the param 255", eventOf(EventType::MatchPhase, kNone, kNone, 255), kView,
         std::nullopt},

        // The view slot 5: slot 5 is now the own slot and slot 0 is another slot.
        {"view slot 5: Footstep of slot 5", eventOf(EventType::Footstep, kSlot5), kSlot5,
         plain(SoundId::Footstep)},
        {"view slot 5: Footstep of slot 0", eventOf(EventType::Footstep, kSlot0), kSlot5,
         at(SoundId::Footstep, kPos)},
        {"view slot 5: WeaponFire of slot 5", eventOf(EventType::WeaponFire, kSlot5, kNone, weapon),
         kSlot5, plain(fire)},
        {"view slot 5: WeaponFire of slot 0", eventOf(EventType::WeaponFire, kSlot0, kNone, weapon),
         kSlot5, at(fire, kPos)},
        {"view slot 5: Death of slot 5", eventOf(EventType::Death, kSlot5, kSlot0), kSlot5,
         plain(SoundId::Death)},
        {"view slot 5: Death of slot 0", eventOf(EventType::Death, kSlot0, kSlot5), kSlot5,
         at(SoundId::Death, kSlot0Origin)},
        {"view slot 5: Damage to slot 0 by slot 5", eventOf(EventType::Damage, kSlot0, kSlot5),
         kSlot5, plain(SoundId::Hit)},
        {"view slot 5: Damage to slot 5 by slot 0", eventOf(EventType::Damage, kSlot5, kSlot0),
         kSlot5, std::nullopt},
        {"view slot 5: MatchPhase Playing", phaseEvent(MatchPhase::Playing), kSlot5,
         plain(SoundId::RoundStart)},
        {"view slot 5: ZoneUnlock", eventOf(EventType::ZoneUnlock, kNone), kSlot5,
         plain(SoundId::ZoneUnlock)},
    };
    REQUIRE(rows.size() == 39U);

    for (const Row &row : rows) {
        CAPTURE(row.name);
        checkCue(soundCue(row.event, state, row.viewSlot), row.cue);
    }
}
