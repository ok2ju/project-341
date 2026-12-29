#pragma once

// Helpers for the tests of T26: the characters by code name, the row of a weapon slot, a world
// whose players have characters, the switch fields and the ammunition of both weapon slots of a
// player, and the commands of a switch. The maps, the player helpers, the round helpers, the shot
// helpers and the weapon helpers come from the locked folders of T06, T07, T10, T12 and T13.
//
// "Rules for the tests" of plan.md: no test uses the size of a table as a number, and a test counts
// Impact and Damage events for the long rifle and the base weapon only.

#include <doctest/doctest.h>

#include "map/map.h"
#include "sim/character.h"
#include "sim/draft.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/weapon.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "acceptance/T06-player-movement/fixture_maps.h"
#include "acceptance/T07-player-collision/players.h"
#include "acceptance/T10-teams-spawns-and-rounds/rounds.h"
#include "acceptance/T12-base-weapon-and-damage/shots.h"
#include "acceptance/T13-spread-recoil-and-reload/weapons.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <ostream>
#include <string>
#include <string_view>

namespace loadout {

using shots::kShooter;
using shots::kTarget;

// --- The tables ----------------------------------------------------------------------------------

// The ID of the character `codeName`.
inline std::uint8_t idOf(std::string_view codeName) {
    const auto table = p341::characterTable();
    for (std::size_t id = 0; id < table.size(); ++id) {
        if (table[id].codeName == codeName) {
            return static_cast<std::uint8_t>(id);
        }
    }
    const std::string name(codeName);
    CAPTURE(name);
    FAIL("the roster has no such character");
    return p341::kNone;
}

inline std::uint8_t bolt() { return idOf("Bolt"); }
inline std::uint8_t mast() { return idOf("Mast"); }

inline p341::WeaponRow rowOf(std::uint8_t weapon) {
    REQUIRE(static_cast<std::size_t>(weapon) < p341::weaponTable().size());
    return p341::weaponTable()[weapon];
}

// The weapon ID that `character` carries in `weaponSlot`, from the character table.
inline std::uint8_t weaponOf(std::uint8_t character, std::uint8_t weaponSlot) {
    if (weaponSlot == p341::kBaseSlot) {
        return p341::kBaseWeapon;
    }
    REQUIRE(static_cast<std::size_t>(character) < p341::characterTable().size());
    return p341::characterTable()[character].signatureWeapon;
}

inline p341::WeaponRow rowOf(std::uint8_t character, std::uint8_t weaponSlot) {
    return rowOf(weaponOf(character, weaponSlot));
}

// The index of `weaponSlot` in `magazine` and `reserve`.
inline std::size_t indexOf(std::uint8_t weaponSlot) {
    return static_cast<std::size_t>(weaponSlot - 1);
}

inline std::uint8_t otherSlot(std::uint8_t weaponSlot) {
    return weaponSlot == p341::kBaseSlot ? p341::kSignatureSlot : p341::kBaseSlot;
}

// --- State ---------------------------------------------------------------------------------------

// The three fields of a switch.
struct Hands {
    std::int32_t timer = 0;
    int pending = 0;
    int hand = p341::kBaseSlot;

    bool operator==(const Hands &) const = default;
};

inline std::ostream &operator<<(std::ostream &out, const Hands &hands) {
    return out << "switchTimer " << hands.timer << ", pendingSlot " << hands.pending
               << ", weaponSlot " << hands.hand;
}

inline Hands handsOf(const p341::World &world, int slot = kShooter) {
    const p341::PlayerState &player = players::playerOf(world, slot);
    return {player.switchTimer, player.pendingSlot, player.weaponSlot};
}

// The magazine and the reserve of both weapon slots.
struct Counts {
    weapons::Ammo base;
    weapons::Ammo signature;

    bool operator==(const Counts &) const = default;
};

inline std::ostream &operator<<(std::ostream &out, const Counts &counts) {
    return out << "slot 1: " << counts.base << "; slot 2: " << counts.signature;
}

inline Counts countsOf(const p341::World &world, int slot = kShooter) {
    const p341::PlayerState &player = players::playerOf(world, slot);
    return {{player.magazine[0], player.reserve[0]}, {player.magazine[1], player.reserve[1]}};
}

inline weapons::Ammo fullAmmo(const p341::WeaponRow &row) { return {row.magazine, row.reserve}; }

// What a player with `character` has at a round start. With no character slot 2 is empty.
inline Counts fullCounts(std::uint8_t character) {
    return {fullAmmo(shots::baseRow()), character == p341::kNone
                                            ? weapons::Ammo{0, 0}
                                            : fullAmmo(rowOf(character, p341::kSignatureSlot))};
}

inline void setCounts(p341::World &world, const Counts &counts, int slot = kShooter) {
    shots::editPlayer(world, slot, [&counts](p341::PlayerState &player) {
        player.magazine = {counts.base.mag, counts.signature.mag};
        player.reserve = {counts.base.res, counts.signature.res};
    });
}

// Puts `weaponSlot` in the hand of `slot`, with full counts, no switch, no reload, no refire wait
// and no recoil. So nothing but a switch blocks a shot on the next Playing tick.
inline void takeInHand(p341::World &world, std::uint8_t weaponSlot, int slot = kShooter) {
    const Counts full = fullCounts(players::playerOf(world, slot).character);
    setCounts(world, full, slot);
    shots::editPlayer(world, slot, [weaponSlot](p341::PlayerState &player) {
        player.weaponSlot = weaponSlot;
        player.pendingSlot = 0;
        player.switchTimer = 0;
        player.reloadTimer = 0;
        player.refireTimer = 0;
        player.recoilOffset = {};
    });
}

// --- The world -----------------------------------------------------------------------------------

inline p341::MatchConfig configOf(std::uint8_t shooterCharacter,
                                  std::uint8_t targetCharacter = p341::kNone) {
    p341::MatchConfig config = p341::neutralMatchConfig();
    config.characters[kShooter] = shooterCharacter;
    config.characters[kTarget] = targetCharacter;
    return config;
}

// A world on `shots::arena()` in Playing. Slot 0 has `character`, and slot 5 has `other`.
struct ArmedWorld : weapons::PlayingWorld {
    explicit ArmedWorld(std::uint8_t character, std::uint8_t other = p341::kNone)
        : PlayingWorld(configOf(character, other)) {}
};

// --- Commands ------------------------------------------------------------------------------------

// `cmd` with a request for `weaponSlot`.
inline p341::UserCmd asking(int weaponSlot, p341::UserCmd cmd = {}) {
    cmd.weapon = static_cast<std::uint8_t>(weaponSlot);
    return cmd;
}

// --- Events --------------------------------------------------------------------------------------

inline int switchCount(const p341::World &world, int slot = kShooter) {
    return players::eventCount(world, p341::EventType::WeaponSwitch, slot);
}

// The `param` of the one WeaponFire event of the last tick.
inline int firedWeapon(const p341::World &world) {
    return shots::theEvent(world, p341::EventType::WeaponFire).param;
}

// The two directions of a switch.
inline constexpr std::array<std::uint8_t, 2> kHands{p341::kBaseSlot, p341::kSignatureSlot};

} // namespace loadout
