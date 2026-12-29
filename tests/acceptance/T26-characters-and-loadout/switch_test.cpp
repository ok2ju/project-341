#include <doctest/doctest.h>

#include "loadout.h"

#include <cmath>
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

// The shooter is slot 0 on its spawn point, with its view at the west wall. "Tick T" is the tick
// that starts a switch.

// Criterion A2 (PLAN 8 "Loadout" and "Firing", decision 148), and the worries "the switch takes 49
// or 51 ticks", "the first shot after a switch comes from the old weapon", "a held request restarts
// the switch on every tick and it never ends" and "a request in the tick with fire still shoots".
// A request during the switch changes nothing when it is 0, the pending slot, 3 or 255 (R1).
// `takeInHand` leaves nothing that blocks a shot, and the control run without a request proves it:
// it fires in tick T.
TEST_CASE("switch: it takes kSwitchTicks ticks with no shot and then the new weapon fires (both "
          "directions and 4 requests during the switch)") {
    REQUIRE(kSwitchTicks > 1);
    const std::uint8_t character = mast();
    for (const std::uint8_t from : kHands) {
        const std::uint8_t to = otherSlot(from);
        CAPTURE(int{from});
        for (const int later : {0, int{to}, 3, 255}) { // the request after tick T
            CAPTURE(later);
            ArmedWorld round(character);
            World &world = round.world;
            takeInHand(world, from);
            const WorldState ready = world.state();

            // The control.
            advance(world, kShooter, wallFire());
            REQUIRE(shotCount(world) == 1);
            REQUIRE(firedWeapon(world) == int{weaponOf(character, from)});
            world.restoreState(ready);

            // Ticks T to T + kSwitchTicks - 1.
            int shots = 0;
            int events = 0;
            BrokenTicks wrong;
            for (int n = 0; n < kSwitchTicks; ++n) {
                advance(world, kShooter, asking(n == 0 ? to : later, wallFire()));
                shots += shotCount(world);
                events += switchCount(world);
                wrong.add(n, handsOf(world) != Hands{kSwitchTicks - n, to, from});
            }
            CAPTURE(wrong.firstTick); // counted from tick T
            CHECK(wrong.count == 0);
            CHECK(shots == 0);
            CHECK(events == 1);
            CHECK(countsOf(world) == fullCounts(character)); // no shot was taken in silence

            // Tick T + kSwitchTicks.
            advance(world, kShooter, asking(later, wallFire()));
            CHECK(handsOf(world) == Hands{0, 0, to});
            CHECK(switchCount(world) == 0);
            REQUIRE(shotCount(world) == 1);
            CHECK(firedWeapon(world) == int{weaponOf(character, to)});
            CHECK(playerOf(world, kShooter).refireTimer == rowOf(character, to).fireInterval);
        }
    }
}

// Criterion R1 (PLAN 8 "Loadout", ADR 6.9), and the worries "a player with no character switches to
// weapon 255 and reads past the table" and "a request for the slot in hand cancels a reload".
TEST_CASE("switch: a request that names no other carried weapon does nothing (table: 9 rows)") {
    struct Row {
        std::string name;
        std::uint8_t character;
        std::uint8_t hand;
        int request;
    };
    const std::vector<Row> rows = {
        {"0 with slot 1 in hand", mast(), kBaseSlot, 0},
        {"0 with slot 2 in hand", mast(), kSignatureSlot, 0},
        {"1 with slot 1 in hand", mast(), kBaseSlot, 1},
        {"2 with slot 2 in hand", mast(), kSignatureSlot, 2},
        {"3 with slot 1 in hand", mast(), kBaseSlot, 3},
        {"3 with slot 2 in hand", mast(), kSignatureSlot, 3},
        {"255 with slot 1 in hand", mast(), kBaseSlot, 255},
        {"2 with no character", kNone, kBaseSlot, 2},
        {"1 with no character", kNone, kBaseSlot, 1},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        ArmedWorld round(row.character);
        World &world = round.world;
        const WeaponRow weapon = rowOf(row.character, row.hand);
        const std::int32_t reloadTimer = weapon.reloadTicks / 2;
        REQUIRE(reloadTimer > 1);
        const float step = recoverStep(weapon);
        REQUIRE(step < 1.0f);

        // A reload runs and the recoil is not zero. Both go on.
        takeInHand(world, row.hand);
        editPlayer(world, kShooter, [&row, reloadTimer](PlayerState &player) {
            player.magazine[indexOf(row.hand)] = 1;
            player.reloadTimer = reloadTimer;
            player.recoilOffset = {2.0f, -2.0f};
        });
        const Counts before = countsOf(world);
        advance(world, kShooter, asking(row.request));
        CHECK(handsOf(world) == Hands{0, 0, row.hand});
        CHECK(switchCount(world) == 0);
        CHECK(reloadTimerOf(world) == reloadTimer - 1);
        CHECK(countsOf(world) == before);
        CHECK(isNearAngle(recoilOf(world).pitch, 2.0f - step));
        CHECK(isNearAngle(recoilOf(world).yaw, -2.0f + step));

        // The request blocks no shot.
        takeInHand(world, row.hand);
        advance(world, kShooter, asking(row.request, wallFire()));
        CHECK(handsOf(world) == Hands{0, 0, row.hand});
        CHECK(switchCount(world) == 0);
        REQUIRE(shotCount(world) == 1);
        CHECK(firedWeapon(world) == int{weaponOf(row.character, row.hand)});
    }
}

// Criterion R1 (night choice 1), and the worry "the way back during a switch is lost or is
// instant". Fire is held for the whole time. The request for the way back comes in one tick.
TEST_CASE("switch: a request for the old slot during a switch starts a full switch back (both "
          "directions)") {
    const int half = kSwitchTicks / 2;
    REQUIRE(half > 1);
    const std::uint8_t character = mast();
    for (const std::uint8_t from : kHands) {
        const std::uint8_t to = otherSlot(from);
        CAPTURE(int{from});
        ArmedWorld round(character);
        World &world = round.world;
        takeInHand(world, from);

        advance(world, kShooter, asking(to, wallFire()));
        REQUIRE(handsOf(world) == Hands{kSwitchTicks, to, from});
        int shots = shotCount(world);
        for (int n = 1; n < half; ++n) {
            advance(world, kShooter, wallFire());
            shots += shotCount(world);
        }
        REQUIRE(handsOf(world) == Hands{kSwitchTicks - half + 1, to, from});

        // The way back starts here.
        advance(world, kShooter, asking(from, wallFire()));
        shots += shotCount(world);
        CHECK(handsOf(world) == Hands{kSwitchTicks, from, from});
        const GameEvent event = theEvent(world, EventType::WeaponSwitch);
        CHECK(int{event.param} == int{weaponOf(character, from)});
        BrokenTicks wrong;
        for (int n = 1; n < kSwitchTicks; ++n) {
            advance(world, kShooter, wallFire());
            shots += shotCount(world);
            wrong.add(n, handsOf(world) != Hands{kSwitchTicks - n, from, from} ||
                             switchCount(world) != 0);
        }
        CAPTURE(wrong.firstTick);
        CHECK(wrong.count == 0);
        CHECK(shots == 0);

        advance(world, kShooter, wallFire());
        CHECK(handsOf(world) == Hands{0, 0, from});
        REQUIRE(shotCount(world) == 1);
        CHECK(firedWeapon(world) == int{weaponOf(character, from)});
    }
}

// Criterion R2 (ADR 8 step 3), and the worries "a request in the tick with fire still shoots" and
// "a reload starts during the switch". A reload starts by key, or by itself when fire is held and
// the magazine is empty (PLAN 8 "Ammo and reload"). Neither starts during the switch, and each
// starts for the new weapon when the switch ends.
TEST_CASE("switch: it comes before the reload and the shot of its tick and a reload waits for its "
          "end (both directions and table: 3 rows)") {
    struct Row {
        std::string name;
        int oldShots; // in the magazine of the weapon that goes away
        int newShots;
        bool hasKey; // the reload key is held in every tick, and fire is held in tick T
    };
    const std::vector<Row> rows = {
        {"the reload key with shots in both magazines", 3, 2, true},
        {"fire with two empty magazines", 0, 0, false},
        {"fire with the new magazine empty", 3, 0, false},
    };
    const std::uint8_t character = mast();
    const std::int32_t reserve = rowOf(character, kSignatureSlot).reserve;
    for (const std::uint8_t from : kHands) {
        const std::uint8_t to = otherSlot(from);
        CAPTURE(int{from});
        REQUIRE(rowOf(character, from).magazine > 3);
        REQUIRE(rowOf(character, to).magazine > 2);
        for (const Row &row : rows) {
            CAPTURE(row.name);
            const bool isFromBase = from == kBaseSlot;
            const Counts used{{isFromBase ? row.oldShots : row.newShots, baseRow().reserve},
                              {isFromBase ? row.newShots : row.oldShots, reserve}};
            ArmedWorld round(character);
            World &world = round.world;
            takeInHand(world, from);
            setCounts(world, used);

            const UserCmd first = row.hasKey ? wallFire(kButtonReload) : wallFire();
            const UserCmd held = row.hasKey ? reloadCmd() : wallFire();
            advance(world, kShooter, asking(to, first));
            CHECK(eventTypes(world) == "WeaponSwitch");
            CHECK(handsOf(world) == Hands{kSwitchTicks, to, from});
            CHECK(reloadTimerOf(world) == 0);
            CHECK(countsOf(world) == used);

            BrokenTicks reloading;
            for (int n = 1; n < kSwitchTicks; ++n) {
                advance(world, kShooter, held);
                reloading.add(n, reloadTimerOf(world) != 0 || shotCount(world) != 0);
            }
            CAPTURE(reloading.firstTick);
            CHECK(reloading.count == 0);

            advance(world, kShooter, held); // tick T + kSwitchTicks
            CHECK(handsOf(world) == Hands{0, 0, to});
            CHECK(reloadTimerOf(world) == rowOf(character, to).reloadTicks);
            CHECK(shotCount(world) == 0);
            CHECK(countsOf(world) == used);
        }
    }
}

// Criterion R3 (PLAN 8 "Firing", decision 131), and the worry "the switch resets the refire timer
// and a rifle shot plus a switch fires faster". The old weapon fires in tick 1, the switch starts
// in tick 2, and fire is held for the whole time.
TEST_CASE("switch: the refire timer of the last shot goes on (both directions)") {
    const std::uint8_t character = mast();
    const int switchEnd = 2 + kSwitchTicks;
    for (const std::uint8_t from : kHands) {
        const std::uint8_t to = otherSlot(from);
        CAPTURE(int{from});
        const int refireEnd = 1 + rowOf(character, from).fireInterval;
        // The rifle keeps the player waiting after the switch, and the base weapon does not.
        REQUIRE((from == kSignatureSlot ? refireEnd > switchEnd : refireEnd < switchEnd));
        const int firstShot = from == kSignatureSlot ? refireEnd : switchEnd;

        ArmedWorld round(character);
        World &world = round.world;
        takeInHand(world, from);
        advance(world, kShooter, wallFire()); // tick 1
        REQUIRE(shotCount(world) == 1);

        int shots = 0;
        for (int tick = 2; tick < firstShot; ++tick) {
            advance(world, kShooter, asking(tick == 2 ? to : 0, wallFire()));
            shots += shotCount(world);
        }
        CHECK(shots == 0);
        advance(world, kShooter, wallFire());
        REQUIRE(shotCount(world) == 1);
        CHECK(firedWeapon(world) == int{weaponOf(character, to)});
    }
}

// Criterion R4 (PLAN 8 "Loadout": the simulation never switches by itself), and the worry "an empty
// signature weapon switches back by itself".
TEST_CASE("switch: an empty signature weapon stays in hand while fire is held (Bolt and Mast)") {
    for (const std::uint8_t character : {bolt(), mast()}) {
        const std::string codeName(characterTable()[character].codeName);
        CAPTURE(codeName);
        ArmedWorld round(character);
        World &world = round.world;
        takeInHand(world, kSignatureSlot);
        const Counts empty{fullAmmo(baseRow()), {0, 0}};
        setCounts(world, empty);

        const int ticks = rowOf(character, kSignatureSlot).reloadTicks + (2 * kSwitchTicks);
        BrokenTicks wrong;
        for (int tick = 1; tick <= ticks; ++tick) {
            advance(world, kShooter, wallFire());
            wrong.add(tick, handsOf(world) != Hands{0, 0, kSignatureSlot} ||
                                switchCount(world) != 0 || shotCount(world) != 0 ||
                                reloadTimerOf(world) != 0 || countsOf(world) != empty);
        }
        CAPTURE(wrong.firstTick);
        CHECK(wrong.count == 0);
    }
}

// Criterion R6 (ADR 8, the table of the phases, decision 275), and the worries "a request in Freeze
// starts a switch" and "a dead player switches".
TEST_CASE("switch: Freeze ignores a request and RoundEnd accepts it and a dead player starts "
          "none") {
    const MapData map = arena();
    MatchConfig config = configOf(mast(), bolt());
    World world;

    SUBCASE("Freeze: a held request starts the switch in the first Playing tick") {
        config.freezeTicks = kFreeze;
        loadWorld(world, map, config);
        for (int tick = 1; tick <= kFreeze; ++tick) {
            CAPTURE(tick);
            advance(world, kShooter, asking(kSignatureSlot));
            REQUIRE(world.state().phase == MatchPhase::Freeze);
            CHECK(handsOf(world) == Hands{0, 0, kBaseSlot});
            CHECK(switchCount(world) == 0);
        }
        advance(world, kShooter, asking(kSignatureSlot));
        REQUIRE(world.state().phase == MatchPhase::Playing);
        CHECK(handsOf(world) == Hands{kSwitchTicks, kSignatureSlot, kBaseSlot});
        CHECK(switchCount(world) == 1);
    }

    SUBCASE("Freeze: a running timer counts down") {
        config.freezeTicks = kFreeze;
        loadWorld(world, map, config);
        editPlayer(world, kShooter, [](PlayerState &player) {
            player.switchTimer = 2;
            player.pendingSlot = kSignatureSlot;
        });
        idle(world, 1);
        CHECK(handsOf(world) == Hands{1, kSignatureSlot, kBaseSlot});
        idle(world, 1);
        REQUIRE(world.state().phase == MatchPhase::Freeze);
        CHECK(handsOf(world) == Hands{0, 0, kSignatureSlot});
    }

    SUBCASE("RoundEnd: a whole switch runs and nothing is fired") {
        config.roundEndTicks = 2 * kSwitchTicks;
        startPlaying(world, map, config);
        winRound(world, kTeamA);
        REQUIRE(world.state().phase == MatchPhase::RoundEnd);
        advance(world, kShooter, asking(kSignatureSlot, wallFire()));
        CHECK(handsOf(world) == Hands{kSwitchTicks, kSignatureSlot, kBaseSlot});
        CHECK(switchCount(world) == 1);
        int shots = 0;
        for (int n = 1; n <= kSwitchTicks; ++n) {
            advance(world, kShooter, wallFire());
            shots += shotCount(world);
        }
        REQUIRE(world.state().phase == MatchPhase::RoundEnd);
        CHECK(handsOf(world) == Hands{0, 0, kSignatureSlot});
        CHECK(shots == 0);
    }

    SUBCASE("a dead player: no switch starts and a running one stands still") {
        config.teamSize = 2; // a teammate lives, so the round goes on
        startPlaying(world, map, config);
        kill(world, kShooter);
        advance(world, kShooter, asking(kSignatureSlot));
        CHECK(handsOf(world) == Hands{0, 0, kBaseSlot});
        CHECK(switchCount(world) == 0);

        editPlayer(world, kShooter, [](PlayerState &player) {
            player.switchTimer = 2;
            player.pendingSlot = kSignatureSlot;
        });
        idle(world, 3);
        REQUIRE(world.state().phase == MatchPhase::Playing);
        CHECK(handsOf(world) == Hands{2, kSignatureSlot, kBaseSlot});
    }
}

// Criterion R8 (ADR 6.7, night choice 10), and the worry "the switch event comes at the end or
// twice or names the old weapon". The player runs, so its origin differs from the one before the
// tick.
TEST_CASE("switch: one event at its start holds the player and the new weapon and the origin (both "
          "directions on slot 0 and on slot 5)") {
    const std::uint8_t character = mast();
    for (const int slot : {kShooter, kTarget}) {
        CAPTURE(slot);
        const UserCmd run = forwardCmd(slot == kShooter ? 0.0f : 180.0f);
        for (const std::uint8_t from : kHands) {
            const std::uint8_t to = otherSlot(from);
            CAPTURE(int{from});
            ArmedWorld round(character, character);
            World &world = round.world;
            takeInHand(world, from, slot);
            for (int tick = 1; tick <= 20; ++tick) {
                advance(world, slot, run);
            }
            const glm::vec3 before = playerOf(world, slot).origin;

            advance(world, slot, asking(to, run));
            const GameEvent event = theEvent(world, EventType::WeaponSwitch);
            const glm::vec3 origin = playerOf(world, slot).origin;
            REQUIRE(glm::distance(before, origin) > 10.0f * kPointTolerance);
            checkEvent(event, {.type = EventType::WeaponSwitch,
                               .player = static_cast<std::uint8_t>(slot),
                               .param = weaponOf(character, to),
                               .pos = origin});

            int later = 0;
            for (int n = 1; n <= kSwitchTicks + 1; ++n) {
                advance(world, slot, UserCmd{});
                later += static_cast<int>(eventsOf(world, EventType::WeaponSwitch).size());
            }
            CHECK(handsOf(world, slot) == Hands{0, 0, to});
            CHECK(later == 0);
        }
    }
}
