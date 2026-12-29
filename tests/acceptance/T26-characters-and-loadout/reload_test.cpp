#include <doctest/doctest.h>

#include "loadout.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace rounds;
using namespace shots;
using namespace weapons;
using namespace loadout;

// Criterion A3 (PLAN 8 "Ammo and reload" and "Recoil"), and the worries "the reload of the old
// weapon ends in the holster", "the reload progress comes back after the switch back", "the reload
// timer of the old weapon fills the new magazine", "the recoil resets at the end of the switch and
// not at its start" and "the recoil was zero before the switch". Both magazines miss shots, so a
// reload that ends for the wrong weapon changes a count.
TEST_CASE("switch: it ends the reload with no progress and resets the recoil at its start (both "
          "directions)") {
    const std::uint8_t character = mast();
    const Counts used{{3, baseRow().reserve}, {2, rowOf(character, kSignatureSlot).reserve}};
    REQUIRE(used.base.mag < baseRow().magazine);
    REQUIRE(used.signature.mag < rowOf(character, kSignatureSlot).magazine);
    for (const std::uint8_t from : kHands) {
        const std::uint8_t to = otherSlot(from);
        CAPTURE(int{from});
        const WeaponRow old = rowOf(character, from);
        const int half = old.reloadTicks / 2;
        ArmedWorld round(character);
        World &world = round.world;
        takeInHand(world, from);
        setCounts(world, used);

        advance(world, kShooter, reloadCmd());
        idle(world, half);
        REQUIRE(reloadTimerOf(world) == old.reloadTicks - half);
        setRecoil(world, kShooter, {3.0f, -3.0f});

        // Tick T.
        advance(world, kShooter, asking(to));
        CHECK(reloadTimerOf(world) == 0);
        CHECK(countsOf(world) == used);
        CHECK(recoilOf(world).pitch == 0.0f);
        CHECK(recoilOf(world).yaw == 0.0f);

        // The old weapon is in the holster for longer than any reload.
        const int holster = kSwitchTicks + old.reloadTicks + rowOf(character, to).reloadTicks;
        BrokenTicks wrong;
        for (int n = 1; n <= holster; ++n) {
            idle(world, 1);
            wrong.add(n, reloadTimerOf(world) != 0 || countsOf(world) != used);
        }
        CAPTURE(wrong.firstTick);
        CHECK(wrong.count == 0);
        REQUIRE(handsOf(world) == Hands{0, 0, to});

        // The way back brings no progress, and a new reload needs all its ticks.
        advance(world, kShooter, asking(from));
        idle(world, kSwitchTicks);
        REQUIRE(handsOf(world) == Hands{0, 0, from});
        CHECK(reloadTimerOf(world) == 0);
        CHECK(countsOf(world) == used);
        advance(world, kShooter, reloadCmd());
        CHECK(reloadTimerOf(world) == old.reloadTicks);
        idle(world, old.reloadTicks - 1);
        CHECK(countsOf(world) == used);
        idle(world, 1);
        CHECK(reloadTimerOf(world) == 0);
        const Counts after = countsOf(world);
        const Ammo filled = from == kBaseSlot ? after.base : after.signature;
        const Ammo other = from == kBaseSlot ? after.signature : after.base;
        CHECK(filled.mag == old.magazine);
        CHECK(other == (from == kBaseSlot ? used.signature : used.base));
    }
}

// Criterion R5, the reload (PLAN 8 "Ammo and reload"): the shots move from the finite reserve, and
// an empty reserve starts no reload. The base weapon misses shots too and gets none.
TEST_CASE(
    "signature weapon: a reload moves shots from its finite reserve (Bolt and Mast and table: 5 "
    "rows)") {
    for (const std::uint8_t character : {bolt(), mast()}) {
        const std::string codeName(characterTable()[character].codeName);
        CAPTURE(codeName);
        const WeaponRow row = rowOf(character, kSignatureSlot);
        const std::int32_t full = row.magazine;
        REQUIRE(full > 3);
        const Ammo base{7, kInfiniteReserve};
        REQUIRE(base.mag < baseRow().magazine);

        struct Reload {
            std::string name;
            Ammo before;
            bool starts;
            Ammo after;
        };
        const std::vector<Reload> rows = {
            {"the reserve is larger", {1, full + 3}, true, {full, 4}},
            {"an empty magazine", {0, full + 3}, true, {full, 3}},
            {"the reserve is too small", {1, 1}, true, {2, 0}},
            {"an empty reserve", {1, 0}, false, {1, 0}},
            {"a full magazine", {full, 5}, false, {full, 5}},
        };
        for (const Reload &reload : rows) {
            CAPTURE(reload.name);
            ArmedWorld round(character);
            World &world = round.world;
            takeInHand(world, kSignatureSlot);
            setCounts(world, {base, reload.before});

            advance(world, kShooter, reloadCmd());
            CHECK(reloadTimerOf(world) == (reload.starts ? row.reloadTicks : 0));
            idle(world, row.reloadTicks - 1);
            CHECK(countsOf(world) == Counts{base, reload.before});
            idle(world, 1);
            CHECK(countsOf(world) == Counts{base, reload.after});
            CHECK(reloadTimerOf(world) == 0);
        }
    }
}
