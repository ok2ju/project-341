#include <doctest/doctest.h>

#include "loadout.h"

#include <cstddef>
#include <cstdint>
#include <string>

using namespace p341;
using namespace players;
using namespace rounds;
using namespace shots;
using namespace weapons;
using namespace loadout;

// Criterion A1 (PLAN 8 "Loadout", decision 266), and the worries "the signature magazine is full
// only after the first switch" and "the spawn test reads the counts of slot 1 twice". The counts
// are read right after `load`, before any tick. The other player has no character.
TEST_CASE("spawn: each character has the base weapon in hand and both weapons full (every "
          "character on slot 0 and on slot 5)") {
    const MapData map = arena();
    REQUIRE_FALSE(characterTable().empty());
    for (std::size_t id = 0; id < characterTable().size(); ++id) {
        const auto character = static_cast<std::uint8_t>(id);
        const std::string codeName(characterTable()[id].codeName);
        CAPTURE(codeName);
        const WeaponRow signature = rowOf(character, kSignatureSlot);
        // The two rows differ, so a slot that holds the counts of the other one shows.
        REQUIRE(fullAmmo(signature) != fullAmmo(baseRow()));

        for (const int slot : {kShooter, kTarget}) {
            CAPTURE(slot);
            MatchConfig config = neutralMatchConfig();
            config.characters[slot] = character;
            World world;
            loadWorld(world, map, config);

            const PlayerState &player = playerOf(world, slot);
            CHECK(int{player.character} == int{character});
            CHECK(handsOf(world, slot) == Hands{0, 0, kBaseSlot});
            CHECK(int{weaponInSlot(player, kBaseSlot)} == int{kBaseWeapon});
            CHECK(int{weaponInSlot(player, kSignatureSlot)} ==
                  int{characterTable()[id].signatureWeapon});
            CHECK(countsOf(world, slot) == Counts{fullAmmo(baseRow()), fullAmmo(signature)});

            const int other = slot == kShooter ? kTarget : kShooter;
            const PlayerState &bare = playerOf(world, other);
            CHECK(int{bare.character} == int{kNone});
            CHECK(int{weaponInSlot(bare, kBaseSlot)} == int{kBaseWeapon});
            CHECK(int{weaponInSlot(bare, kSignatureSlot)} == int{kNone});
            CHECK(countsOf(world, other) == Counts{fullAmmo(baseRow()), Ammo{0, 0}});
        }
    }
}

// Criterion A1, the shot. Bolt and Mast only: a later weapon kind can need more than one tick of
// fire for its first shot.
TEST_CASE("spawn: after a switch the first shot is one of the signature weapon (Bolt and Mast on "
          "slot 0 and on slot 5)") {
    for (const std::uint8_t character : {bolt(), mast()}) {
        const std::string codeName(characterTable()[character].codeName);
        CAPTURE(codeName);
        for (const int slot : {kShooter, kTarget}) {
            CAPTURE(slot);
            // Each player looks at the wall behind it.
            const UserCmd fire = fireAlong(slot == kShooter ? 180.0f : 0.0f);
            ArmedWorld round(character, character);
            World &world = round.world;

            advance(world, slot, asking(kSignatureSlot));
            idle(world, kSwitchTicks - 1);
            REQUIRE(shotCount(world, slot) == 0);
            advance(world, slot, fire);

            REQUIRE(shotCount(world, slot) == 1);
            CHECK(firedWeapon(world) == int{characterTable()[character].signatureWeapon});
            const WeaponRow row = rowOf(character, kSignatureSlot);
            CHECK(countsOf(world, slot) ==
                  Counts{fullAmmo(baseRow()), Ammo{row.magazine - 1, row.reserve}});
        }
    }
}
