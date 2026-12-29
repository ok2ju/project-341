#include <doctest/doctest.h>

#include "loadout.h"

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace rounds;
using namespace shots;
using namespace weapons;
using namespace loadout;

namespace {

// An ID with no row, also when the roster is full.
constexpr std::uint8_t kUnknown = 211;

// True when `text` holds `number` as a whole number: "slot 1" holds 1 and "slot 11" does not.
bool hasNumber(const std::string &text, int number) {
    std::string digits;
    for (const char letter : text + " ") {
        if (std::isdigit(static_cast<unsigned char>(letter)) != 0) {
            digits += letter;
        } else {
            if (digits == std::to_string(number)) {
                return true;
            }
            digits.clear();
        }
    }
    return false;
}

} // namespace

// Criterion A4, the simulation (PLAN 8 "Match values", ADR 6.4), and the worry "duplicates are
// refused".
TEST_CASE("load: one character in all 10 slots is accepted (every character)") {
    const MapData map = movement::spawnCountMap(kMaxTeamSize, kMaxTeamSize);
    REQUIRE_FALSE(characterTable().empty());
    for (std::size_t id = 0; id < characterTable().size(); ++id) {
        CAPTURE(id);
        MatchConfig config = neutralMatchConfig();
        config.teamSize = kMaxTeamSize;
        for (std::uint8_t &character : config.characters) {
            character = static_cast<std::uint8_t>(id);
        }
        World world;
        const LoadResult result = world.load(map, config, 1);
        CAPTURE(result.message);
        REQUIRE(result.ok);
        CHECK(result.message == "");
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            CAPTURE(slot);
            CHECK(std::size_t{playerOf(world, slot).character} == id);
        }
    }
}

// Criterion R9 (decisions 153 and 208, night choice 6), and the worries "an unknown ID passes load
// and crashes later" and "a failed load changes the world". The refused config has another team
// size than the running one, so a world that takes a part of it shows.
TEST_CASE("load: a character with no row on an active slot is an error that names the slot and "
          "keeps the world (4 slots and 3 IDs)") {
    const MapData map = arena();
    const auto firstUnknown = static_cast<std::uint8_t>(characterTable().size());
    for (const std::uint8_t id : {firstUnknown, kUnknown, std::uint8_t{kNone - 1}}) {
        CAPTURE(int{id});
        for (const int slot : {0, 1, 5, 6}) {
            CAPTURE(slot);
            World world;
            loadWorld(world, map, configOf(mast(), bolt()));
            advance(world, kShooter, asking(kSignatureSlot, wallFire()));
            const WorldState before = world.state();
            const std::uint64_t hash = world.hash();

            MatchConfig config = neutralMatchConfig();
            config.teamSize = 2;
            config.characters[slot] = id;
            const LoadResult result = world.load(map, config, 2);

            CHECK_FALSE(result.ok);
            CAPTURE(result.message);
            CHECK(hasNumber(result.message, slot));
            CHECK(sameBytes(world.state(), before));
            CHECK(world.hash() == hash);
            CHECK(world.config().teamSize == 1);
            CHECK(int{world.config().characters[kShooter]} == int{mast()});
            CHECK(int{world.config().characters[kTarget]} == int{bolt()});
            CHECK(int{world.config().characters[1]} == int{kNone});
        }
    }
}

// Criterion R9, and the worry "an unknown ID on an inactive slot blocks the match".
TEST_CASE("load: a character with no row on an inactive slot is accepted and stays out of the "
          "state (1v1 and solo)") {
    const MapData map = arena();
    for (const bool isSolo : {false, true}) {
        CAPTURE(isSolo);
        MatchConfig config = neutralMatchConfig();
        config.solo = isSolo;
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            const bool isActive = slot == kShooter || (slot == kTarget && !isSolo);
            config.characters[slot] = isActive ? mast() : kUnknown;
        }
        World world;
        const LoadResult result = world.load(map, config, 1);
        CAPTURE(result.message);
        REQUIRE(result.ok);
        idle(world, 1);
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            CAPTURE(slot);
            const bool isActive = slot == kShooter || (slot == kTarget && !isSolo);
            REQUIRE(playerOf(world, slot).active == isActive);
            CHECK(int{playerOf(world, slot).character} == (isActive ? int{mast()} : int{kNone}));
        }
    }
}

// Criterion R9, the defaults (PLAN 11: the neutral value of a new field).
TEST_CASE("load: the default config and the neutral config have no character") {
    const MatchConfig defaults;
    const MatchConfig neutral = neutralMatchConfig();
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        CAPTURE(slot);
        CHECK(int{defaults.characters[slot]} == int{kNone});
        CHECK(int{neutral.characters[slot]} == int{kNone});
    }
}

// Criterion R10 (PLAN 8 "Weapon row" and PLAN 14 "Characters"). M1 compares the values of the two
// new weapon rows with PLAN 14.
TEST_CASE(
    "tables: each character has a unique code name and a weight and a signature weapon with a "
    "finite reserve") {
    CHECK(baseRow().reserve == kInfiniteReserve);
    REQUIRE_FALSE(characterTable().empty());
    std::set<std::string> names;
    for (const CharacterRow &row : characterTable()) {
        const std::string codeName(row.codeName);
        CAPTURE(codeName);
        CHECK(codeName != "");
        CHECK(names.insert(codeName).second);
        CHECK(row.draftWeight >= 0.0f);
        CHECK(int{row.signatureWeapon} != int{kBaseWeapon});
        REQUIRE(std::size_t{row.signatureWeapon} < weaponTable().size());
        CHECK(weaponTable()[row.signatureWeapon].reserve > 0);
        CHECK(weaponTable()[row.signatureWeapon].magazine > 0);
    }
    CHECK(int{weaponOf(bolt(), kSignatureSlot)} != int{weaponOf(mast(), kSignatureSlot)});
}
