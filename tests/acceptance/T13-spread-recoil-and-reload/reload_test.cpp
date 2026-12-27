#include <doctest/doctest.h>

#include "weapons.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace rounds;
using namespace shots;
using namespace weapons;

// Criterion A5 (PLAN 8 "Ammo and reload", decisions 148 and 257): one test case per rule. `M` is
// `row.magazine`, `R` is `row.reloadTicks` and `I` is `row.fireInterval`. "Tick 1" is the first
// tick after the restore. The shooter is slot 0, and it fires level at the west wall.

namespace {

// A magazine that is neither full nor empty, and a finite reserve. Test inputs.
const std::int32_t kSomeShots = 10;
const std::int32_t kSomeReserve = 5;

} // namespace

TEST_CASE("reload: the round start refills the magazine and the reserve") {
    const WeaponRow weapon = baseRow();
    MatchConfig config = neutralMatchConfig();
    config.teamSize = 2;
    config.roundEndTicks = kRoundEnd;
    const MapData map = arena();
    World world;
    loadWorld(world, map, config);

    // Every active slot has a full magazine, the reserve of the row and no reload. T13 uses
    // index 0, and index 1 stays 0.
    const auto checkFull = [&world, &weapon](const char *when) {
        CAPTURE(when);
        int active = 0;
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            const PlayerState &player = playerOf(world, slot);
            if (!player.active) {
                continue;
            }
            ++active;
            CAPTURE(slot);
            CHECK(ammoOf(world, slot) == Ammo{weapon.magazine, weapon.reserve});
            CHECK(player.reloadTimer == 0);
            CHECK(player.magazine[1] == 0);
            CHECK(player.reserve[1] == 0);
        }
        REQUIRE(active == 4);
    };
    checkFull("after load");

    enterPlaying(world);
    playRound(world, kTeamA);
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        if (isActiveSlot(config, slot)) {
            editPlayer(world, slot, [](PlayerState &player) {
                player.magazine[0] = 3;
                player.reserve[0] = 7;
                player.reloadTimer = 9;
            });
        }
    }
    idle(world, 1); // the first tick of round 2
    REQUIRE(world.state().roundTimer == 1);
    REQUIRE(world.state().roundsWon == Score{1, 0});
    checkFull("after the first tick of the next round");
}

TEST_CASE("reload: a shot takes one from the magazine and no other tick takes any") {
    const WeaponRow weapon = baseRow();
    REQUIRE(weapon.magazine > 3);
    PlayingWorld round;
    World &world = round.world;
    REQUIRE(magOf(world) == weapon.magazine);

    int shots = 0;
    BrokenTicks wrong;
    for (int tick = 1; tick <= 3 * weapon.fireInterval; ++tick) {
        const std::int32_t before = magOf(world);
        advance(world, kShooter, wallFire());
        shots += shotCount(world);
        wrong.add(tick, magOf(world) != before - shotCount(world));
    }
    REQUIRE(shots == 3);
    CAPTURE(wrong.firstTick);
    CHECK(wrong.count == 0);
    CHECK(ammoOf(world) == Ammo{weapon.magazine - 3, weapon.reserve});
}

TEST_CASE("reload: nothing refills the magazine or the reserve inside a round") {
    const WeaponRow weapon = baseRow();
    REQUIRE(weapon.magazine > 5);
    PlayingWorld round;
    World &world = round.world;
    setAmmo(world, kShooter, 5, 9);

    BrokenTicks changed;
    for (int tick = 1; tick <= 2 * weapon.reloadTicks; ++tick) {
        idle(world, 1);
        changed.add(tick, ammoOf(world) != Ammo{5, 9} || reloadTimerOf(world) != 0);
    }
    REQUIRE(world.state().phase == MatchPhase::Playing);
    CAPTURE(changed.firstTick);
    CHECK(changed.count == 0);
}

// The worry "a reload starts with a full magazine or an empty reserve".
TEST_CASE("reload: the key starts a reload when shots are missing and the reserve has some (table: "
          "7 rows)") {
    const WeaponRow weapon = baseRow();
    const std::int32_t full = weapon.magazine;
    REQUIRE(full > kSomeShots);

    struct Row {
        std::string name;
        Ammo ammo;
        bool starts;
    };
    const std::vector<Row> rows = {
        {"full magazine, infinite reserve", {full, kInfiniteReserve}, false},
        {"full magazine, reserve 5", {full, kSomeReserve}, false},
        {"magazine 10, reserve 0", {kSomeShots, 0}, false},
        {"magazine 0, reserve 0", {0, 0}, false},
        {"magazine 10, infinite reserve", {kSomeShots, kInfiniteReserve}, true},
        {"magazine 10, reserve 5", {kSomeShots, kSomeReserve}, true},
        {"magazine 0, reserve 5", {0, kSomeReserve}, true},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        PlayingWorld round;
        World &world = round.world;
        setAmmo(world, kShooter, row.ammo.mag, row.ammo.res);

        advance(world, kShooter, reloadCmd());
        CHECK(reloadTimerOf(world) == (row.starts ? weapon.reloadTicks : 0));
        CHECK(ammoOf(world) == row.ammo); // a start changes neither
        CHECK(shotCount(world) == 0);
    }
}

TEST_CASE("reload: an empty magazine starts a reload by itself while fire is held") {
    const WeaponRow weapon = baseRow();
    const int reloadTicks = weapon.reloadTicks;
    REQUIRE(weapon.fireInterval <= reloadTicks); // the refire wait is over when the reload ends
    PlayingWorld round;
    World &world = round.world;
    setAmmo(world, kShooter, 1, weapon.reserve);

    // Tick 1: the last shot.
    advance(world, kShooter, wallFire());
    REQUIRE(shotCount(world) == 1);
    CHECK(magOf(world) == 0);
    CHECK(reloadTimerOf(world) == 0);

    SUBCASE("fire held: the reload starts on tick 2 and the next shot is on tick 2 + R") {
        advance(world, kShooter, wallFire());
        CHECK(shotCount(world) == 0);
        CHECK(reloadTimerOf(world) == reloadTicks);

        int shots = 0;
        for (int tick = 3; tick <= reloadTicks + 1; ++tick) {
            advance(world, kShooter, wallFire());
            shots += shotCount(world);
        }
        CHECK(shots == 0);
        CHECK(magOf(world) == 0);

        advance(world, kShooter, wallFire()); // tick 2 + R
        CHECK(shotCount(world) == 1);
        CHECK(magOf(world) == weapon.magazine - 1);
        CHECK(reloadTimerOf(world) == 0);
    }

    SUBCASE("control: fire released after tick 1 and no reload starts in R ticks") {
        BrokenTicks started;
        for (int tick = 2; tick <= reloadTicks + 1; ++tick) {
            idle(world, 1);
            started.add(tick, reloadTimerOf(world) != 0 || magOf(world) != 0);
        }
        CAPTURE(started.firstTick);
        CHECK(started.count == 0);
    }
}

// The worry "a reload ends one tick early or late". The key is held on tick T only. Row 2 holds
// fire from tick T + 1 on.
TEST_CASE("reload: a reload fills the magazine after reloadTicks ticks and allows a shot on that "
          "tick (table: 2 rows)") {
    const WeaponRow weapon = baseRow();
    const int reloadTicks = weapon.reloadTicks;
    REQUIRE(weapon.magazine > kSomeShots);

    for (const bool holdsFire : {false, true}) {
        CAPTURE(holdsFire);
        PlayingWorld round;
        World &world = round.world;
        setAmmo(world, kShooter, kSomeShots, weapon.reserve);
        const UserCmd later = holdsFire ? wallFire() : UserCmd{};

        // Tick T.
        advance(world, kShooter, reloadCmd());
        REQUIRE(reloadTimerOf(world) == reloadTicks);

        // Ticks T + 1 to T + R - 1.
        int shots = 0;
        BrokenTicks wrongTimer;
        BrokenTicks changedMagazine;
        for (int n = 1; n < reloadTicks; ++n) {
            advance(world, kShooter, later);
            shots += shotCount(world);
            wrongTimer.add(n, reloadTimerOf(world) != reloadTicks - n);
            changedMagazine.add(n, magOf(world) != kSomeShots);
        }
        CAPTURE(wrongTimer.firstTick);
        CAPTURE(changedMagazine.firstTick);
        CHECK(wrongTimer.count == 0);
        CHECK(changedMagazine.count == 0);
        CHECK(shots == 0);

        // Tick T + R.
        advance(world, kShooter, later);
        CHECK(reloadTimerOf(world) == 0);
        CHECK(shotCount(world) == (holdsFire ? 1 : 0));
        CHECK(magOf(world) == (holdsFire ? weapon.magazine - 1 : weapon.magazine));
    }
}

// The worry "a reload loses or invents shots at its end".
TEST_CASE("reload: the end of a reload moves shots from the reserve to the magazine (table: 5 "
          "rows)") {
    const WeaponRow weapon = baseRow();
    const std::int32_t full = weapon.magazine;
    REQUIRE(full > 15); // the rows need a magazine of 16 to 39 shots
    REQUIRE(full < 40);

    struct Row {
        std::string name;
        Ammo before;
        Ammo after;
    };
    const std::vector<Row> rows = {
        {"a reserve larger than the gap", {10, 50}, {full, 60 - full}},
        {"a reserve smaller than the gap", {10, 5}, {15, 0}},
        {"an empty magazine", {0, 40}, {full, 40 - full}},
        {"the last shot of the reserve", {full - 1, 1}, {full, 0}},
        {"an infinite reserve", {10, kInfiniteReserve}, {full, kInfiniteReserve}},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        PlayingWorld round;
        World &world = round.world;
        setAmmo(world, kShooter, row.before.mag, row.before.res);

        advance(world, kShooter, reloadCmd());
        REQUIRE(reloadTimerOf(world) == weapon.reloadTicks);
        idle(world, weapon.reloadTicks - 1);
        CHECK(ammoOf(world) == row.before); // up to the tick before the end
        idle(world, 1);
        CHECK(ammoOf(world) == row.after);
        CHECK(reloadTimerOf(world) == 0);
    }
}

// The worry "a reload is interrupted by fire".
TEST_CASE("reload: firing cannot interrupt a reload") {
    const WeaponRow weapon = baseRow();
    const int reloadTicks = weapon.reloadTicks;
    REQUIRE(weapon.magazine > kSomeShots);
    PlayingWorld round;
    World &world = round.world;
    setAmmo(world, kShooter, kSomeShots, weapon.reserve);

    // The key on tick 1, fire on every tick. The timer is R after tick 1 and 1 after tick R.
    int shots = 0;
    BrokenTicks wrong;
    for (int tick = 1; tick <= reloadTicks; ++tick) {
        advance(world, kShooter, wallFire(tick == 1 ? kButtonReload : std::uint16_t{0}));
        shots += shotCount(world);
        wrong.add(tick,
                  reloadTimerOf(world) != reloadTicks - (tick - 1) || magOf(world) != kSomeShots);
    }
    CAPTURE(wrong.firstTick);
    CHECK(wrong.count == 0);
    CHECK(shots == 0);
}

TEST_CASE("reload: the key wins over fire on the same tick") {
    const WeaponRow weapon = baseRow();
    REQUIRE(weapon.magazine > kSomeShots);
    PlayingWorld round;
    World &world = round.world;
    setAmmo(world, kShooter, kSomeShots, weapon.reserve);

    advance(world, kShooter, wallFire(kButtonReload));
    CHECK(shotEventCount(world) == 0U);
    CHECK(magOf(world) == kSomeShots);
    CHECK(reloadTimerOf(world) == weapon.reloadTicks);
}

// The reload bit is a level: a key that stays down starts no second reload.
TEST_CASE("reload: a full magazine starts no reload while the key stays held") {
    const WeaponRow weapon = baseRow();
    REQUIRE(weapon.magazine > kSomeShots);
    PlayingWorld round;
    World &world = round.world;
    setAmmo(world, kShooter, kSomeShots, weapon.reserve);

    for (int tick = 1; tick <= weapon.reloadTicks + 1; ++tick) {
        advance(world, kShooter, reloadCmd());
    }
    REQUIRE(magOf(world) == weapon.magazine);
    REQUIRE(reloadTimerOf(world) == 0);

    BrokenTicks restarted;
    for (int tick = 1; tick <= weapon.fireInterval; ++tick) {
        advance(world, kShooter, reloadCmd());
        restarted.add(tick, reloadTimerOf(world) != 0 || magOf(world) != weapon.magazine);
    }
    CAPTURE(restarted.firstTick);
    CHECK(restarted.count == 0);
}

// The worry "a reload slows the player". Two worlds get forward 1 on every tick and a jump from
// tick 10 on. One of them starts a reload on tick 1.
TEST_CASE("reload: a reload never restricts movement") {
    const WeaponRow weapon = baseRow();
    const int ticks = 50;
    REQUIRE(weapon.magazine > kSomeShots);
    REQUIRE(weapon.reloadTicks > ticks); // the reload runs through the whole test
    PlayingWorld plain;
    PlayingWorld reloading;
    setAmmo(plain.world, kShooter, kSomeShots, weapon.reserve);
    setAmmo(reloading.world, kShooter, kSomeShots, weapon.reserve);
    const glm::vec3 start = playerOf(plain.world, kShooter).origin;

    bool wasAirborne = false;
    BrokenTicks differing;
    for (int tick = 1; tick <= ticks; ++tick) {
        const UserCmd cmd = forwardCmd(0.0f, tick >= 10 ? kButtonJump : std::uint16_t{0});
        UserCmd withKey = cmd;
        if (tick == 1) {
            withKey.buttons = static_cast<std::uint16_t>(cmd.buttons | kButtonReload);
        }
        advance(plain.world, kShooter, cmd);
        advance(reloading.world, kShooter, withKey);

        const PlayerState &expected = playerOf(plain.world, kShooter);
        wasAirborne = wasAirborne || !expected.grounded;
        differing.add(tick, !hasSameMotion(playerOf(reloading.world, kShooter), expected));
    }
    // The reload ran on every tick, and the player did move and jump.
    REQUIRE(reloadTimerOf(reloading.world) == weapon.reloadTicks - (ticks - 1));
    REQUIRE(reloadTimerOf(plain.world) == 0);
    REQUIRE(playerOf(plain.world, kShooter).origin.x > start.x + 16.0f);
    REQUIRE(wasAirborne);
    CAPTURE(differing.firstTick);
    CHECK(differing.count == 0);
}

// The worry "the empty weapon still fires or draws random numbers".
TEST_CASE("reload: an empty magazine with an empty reserve fires nothing and starts nothing") {
    const WeaponRow weapon = baseRow();
    PlayingWorld round;
    World &world = round.world;
    setAmmo(world, kShooter, 0, 0);
    const Pcg32 rng = world.state().rng;

    BrokenTicks acting;
    for (int tick = 1; tick <= 3 * weapon.fireInterval; ++tick) {
        advance(world, kShooter, wallFire());
        const bool isIdle = shotEventCount(world) == 0U && ammoOf(world) == Ammo{0, 0} &&
                            reloadTimerOf(world) == 0 &&
                            playerOf(world, kShooter).refireTimer == 0 &&
                            sameRng(world.state().rng, rng);
        acting.add(tick, !isIdle);
    }
    CAPTURE(acting.firstTick);
    CHECK(acting.count == 0);
}

// Choice 10 of plan.md: a reload waits in Freeze, the key starts one in RoundEnd, and the automatic
// start belongs to Playing.
TEST_CASE("reload: the phases (table: 3 rows)") {
    const WeaponRow weapon = baseRow();
    const int reloadTicks = weapon.reloadTicks;
    REQUIRE(weapon.magazine > kSomeShots);

    SUBCASE("Freeze: the key waits for the first Playing tick") {
        MatchConfig config = neutralMatchConfig();
        config.freezeTicks = kFreeze;
        const MapData map = arena();
        World world;
        loadWorld(world, map, config);
        setAmmo(world, kShooter, kSomeShots, weapon.reserve);

        BrokenTicks started;
        for (int tick = 1; tick <= kFreeze; ++tick) {
            advance(world, kShooter, reloadCmd());
            REQUIRE(world.state().phase == MatchPhase::Freeze);
            started.add(tick, reloadTimerOf(world) != 0);
        }
        CAPTURE(started.firstTick);
        CHECK(started.count == 0);

        advance(world, kShooter, reloadCmd());
        REQUIRE(world.state().phase == MatchPhase::Playing);
        CHECK(reloadTimerOf(world) == reloadTicks);
    }

    SUBCASE("RoundEnd: the key starts a reload and the reload counts down") {
        PlayingWorld round;
        World &world = round.world;
        winRound(world, kTeamA);
        setAmmo(world, kShooter, kSomeShots, weapon.reserve);

        advance(world, kShooter, reloadCmd());
        REQUIRE(world.state().phase == MatchPhase::RoundEnd);
        CHECK(reloadTimerOf(world) == reloadTicks);
        idle(world, 1);
        REQUIRE(world.state().phase == MatchPhase::RoundEnd);
        CHECK(reloadTimerOf(world) == reloadTicks - 1);
    }

    SUBCASE("RoundEnd: an empty magazine with fire held starts no reload") {
        PlayingWorld round;
        World &world = round.world;
        winRound(world, kTeamA);
        setAmmo(world, kShooter, 0, weapon.reserve);

        advance(world, kShooter, wallFire());
        REQUIRE(world.state().phase == MatchPhase::RoundEnd);
        CHECK(reloadTimerOf(world) == 0);
        CHECK(shotCount(world) == 0);
    }
}

// The worry "a dead player's timer runs".
TEST_CASE("reload: the reload timer of a dead player does not run") {
    PlayingWorld round;
    World &world = round.world;
    editPlayer(world, kShooter, [](PlayerState &player) {
        player.alive = false;
        player.magazine[0] = kSomeShots;
        player.reloadTimer = 7;
    });
    idle(world, 5);
    CHECK(reloadTimerOf(world) == 7);
    CHECK(magOf(world) == kSomeShots);
}
