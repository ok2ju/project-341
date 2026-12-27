#include <doctest/doctest.h>

#include "weapons.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

using namespace p341;
using namespace movement;
using namespace players;
using namespace rounds;
using namespace shots;
using namespace weapons;

// Criterion A3, and the worries "recoil passes recoilMax", "recovers past 0", "recovers on a shot
// tick" and "survives a round start". Each SUBCASE is one row of the table of plan.md. The shooter
// stands on its spawn point and fires level at the west wall. A `recoilOffset` is written
// (pitch, yaw).
TEST_CASE("recoil: adds and stops at recoilMax and recovers and resets (table: 13 rows)") {
    const WeaponRow weapon = baseRow();
    const float kick = weapon.recoilPitch;
    const float most = weapon.recoilMax;
    const float step = recoverStep(weapon);
    // What the rows need of the [tune] values: a shot and a tick of recovery are larger than the
    // tolerance, and the restored offsets of 2 and 3 degrees lie inside recoilMax.
    REQUIRE(kick > step);
    REQUIRE(kick < most);
    REQUIRE(weapon.recoilYaw > 0.0f);
    REQUIRE(step > 4.0f * kAngleTolerance);
    REQUIRE(10.0f * step < 2.0f);
    REQUIRE(most >= 3.0f);

    const MapData map = arena();
    MatchConfig config = neutralMatchConfig();
    World world;

    SUBCASE("adds: one shot from (0, 0)") {
        startPlaying(world, map, config);
        advance(world, kShooter, wallFire());
        REQUIRE(shotCount(world) == 1);
        const RecoilOffset recoil = recoilOf(world);
        CAPTURE(recoil.pitch);
        CAPTURE(recoil.yaw);
        CHECK(isNearAngle(recoil.pitch, kick));
        CHECK(std::abs(recoil.yaw) <= weapon.recoilYaw + kAngleTolerance);
    }

    SUBCASE("adds: the yaw of 20 single shots from (0, 0) goes to both sides") {
        startPlaying(world, map, config);
        int above = 0;
        int under = 0;
        for (int shot = 1; shot <= 20; ++shot) {
            readyShot(world, kShooter); // the generator goes on
            advance(world, kShooter, wallFire());
            REQUIRE(shotCount(world) == 1);
            above += recoilOf(world).yaw > 0.0f ? 1 : 0;
            under += recoilOf(world).yaw < 0.0f ? 1 : 0;
        }
        CAPTURE(above);
        CAPTURE(under);
        CHECK(above > 0);
        CHECK(under > 0);
    }

    SUBCASE("stops: one shot from a pitch of recoilMax - recoilPitch / 2") {
        startPlaying(world, map, config);
        readyShot(world, kShooter, {most - kick * 0.5f, 0.0f});
        advance(world, kShooter, wallFire());
        REQUIRE(shotCount(world) == 1);
        const float pitch = recoilOf(world).pitch;
        CAPTURE(pitch);
        CHECK(isNearAngle(pitch, most));
    }

    SUBCASE("stops: 10 shots each from a yaw of recoilMax and of -recoilMax") {
        startPlaying(world, map, config);
        BrokenTicks over;
        for (const float start : {most, -most}) {
            for (int shot = 1; shot <= 10; ++shot) {
                readyShot(world, kShooter, {0.0f, start});
                advance(world, kShooter, wallFire());
                REQUIRE(shotCount(world) == 1);
                over.add(shot, std::abs(recoilOf(world).yaw) > most + kAngleTolerance);
            }
        }
        CAPTURE(over.firstTick); // a shot of 1 to 10
        CHECK(over.count == 0);
    }

    SUBCASE("stops: fire held for a whole magazine") {
        startPlaying(world, map, config);
        const int mostTicks = weapon.magazine * weapon.fireInterval;
        int shots = 0;
        BrokenTicks over;
        for (int tick = 1; tick <= mostTicks && shots < weapon.magazine; ++tick) {
            advance(world, kShooter, wallFire());
            shots += shotCount(world);
            const RecoilOffset recoil = recoilOf(world);
            over.add(tick, recoil.pitch > most + kAngleTolerance ||
                               std::abs(recoil.yaw) > most + kAngleTolerance);
        }
        REQUIRE(shots == weapon.magazine);
        CAPTURE(over.firstTick);
        CHECK(over.count == 0);
    }

    SUBCASE("recovers: 10 ticks with no fire from (2, -2)") {
        startPlaying(world, map, config);
        setRecoil(world, kShooter, {2.0f, -2.0f});
        idle(world, 10);
        const RecoilOffset recoil = recoilOf(world);
        CAPTURE(recoil.pitch);
        CAPTURE(recoil.yaw);
        CHECK(isNearAngle(recoil.pitch, 2.0f - 10.0f * step));
        CHECK(isNearAngle(recoil.yaw, -2.0f + 10.0f * step));
    }

    SUBCASE("recovers: stops at 0 from (step / 2, -step / 2)") {
        startPlaying(world, map, config);
        setRecoil(world, kShooter, {step * 0.5f, -step * 0.5f});
        for (int tick = 1; tick <= 2; ++tick) {
            idle(world, 1);
            const RecoilOffset recoil = recoilOf(world);
            CAPTURE(tick);
            CAPTURE(recoil.pitch);
            CAPTURE(recoil.yaw);
            CHECK(isNearAngle(recoil.pitch, 0.0f));
            CHECK(isNearAngle(recoil.yaw, 0.0f));
        }
    }

    SUBCASE("recovers: not on a shot tick") {
        startPlaying(world, map, config);
        advance(world, kShooter, wallFire());
        REQUIRE(shotCount(world) == 1);
        const RecoilOffset shot = recoilOf(world);
        CAPTURE(shot.pitch);
        CAPTURE(shot.yaw);
        CHECK(isNearAngle(shot.pitch, kick)); // and not kick - step

        // The tick after it recovers both parts toward 0.
        idle(world, 1);
        const RecoilOffset next = recoilOf(world);
        CAPTURE(next.pitch);
        CAPTURE(next.yaw);
        CHECK(isNearAngle(next.pitch, kick - step));
        CHECK(isNearAngle(std::abs(next.yaw), std::max(std::abs(shot.yaw) - step, 0.0f)));
    }

    SUBCASE("recovers: in the 5 ticks of a freeze from (2, 2)") {
        config.freezeTicks = 5;
        loadWorld(world, map, config);
        setRecoil(world, kShooter, {2.0f, 2.0f});
        for (int tick = 1; tick <= 5; ++tick) {
            idle(world, 1);
            REQUIRE(world.state().phase == MatchPhase::Freeze);
        }
        const RecoilOffset recoil = recoilOf(world);
        CAPTURE(recoil.pitch);
        CAPTURE(recoil.yaw);
        CHECK(isNearAngle(recoil.pitch, 2.0f - 5.0f * step));
        CHECK(isNearAngle(recoil.yaw, 2.0f - 5.0f * step));
    }

    SUBCASE("recovers: in 5 ticks of RoundEnd from (2, 2)") {
        startPlaying(world, map, config);
        winRound(world, kTeamA);
        setRecoil(world, kShooter, {2.0f, 2.0f});
        idle(world, 5);
        REQUIRE(world.state().phase == MatchPhase::RoundEnd);
        const RecoilOffset recoil = recoilOf(world);
        CAPTURE(recoil.pitch);
        CAPTURE(recoil.yaw);
        CHECK(isNearAngle(recoil.pitch, 2.0f - 5.0f * step));
        CHECK(isNearAngle(recoil.yaw, 2.0f - 5.0f * step));
    }

    SUBCASE("resets: the next round starts with (3, -3)") {
        config.roundEndTicks = kRoundEnd;
        startPlaying(world, map, config);
        playRound(world, kTeamA);
        setRecoil(world, kShooter, {3.0f, -3.0f});
        idle(world, 1); // the first tick of round 2
        REQUIRE(world.state().phase == MatchPhase::Playing);
        REQUIRE(world.state().roundTimer == 1);
        const RecoilOffset recoil = recoilOf(world);
        CAPTURE(recoil.pitch);
        CAPTURE(recoil.yaw);
        CHECK(recoil.pitch == 0.0f);
        CHECK(recoil.yaw == 0.0f);
    }

    SUBCASE("resets: a second load") {
        startPlaying(world, map, config);
        advance(world, kShooter, wallFire());
        REQUIRE(recoilOf(world).pitch > 0.0f);
        loadWorld(world, map, config);
        int withRecoil = 0;
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            const RecoilOffset recoil = recoilOf(world, slot);
            withRecoil += recoil.pitch != 0.0f || recoil.yaw != 0.0f ? 1 : 0;
        }
        CHECK(withRecoil == 0);
    }

    SUBCASE("a dead player keeps (2, 2) for 5 ticks") {
        startPlaying(world, map, config);
        editPlayer(world, kShooter, [](PlayerState &player) {
            player.alive = false;
            player.recoilOffset = {2.0f, 2.0f};
        });
        idle(world, 5);
        const RecoilOffset recoil = recoilOf(world);
        CHECK(recoil.pitch == 2.0f);
        CHECK(recoil.yaw == 2.0f);
    }
}

// Criterion A4, and the worry "a shot or the recoil changes yaw or pitch of the player". The view
// of the command moves on every tick and its pitch passes 89, where a shot clamps its own pitch.
TEST_CASE("recoil: the simulation never writes the view angles of a player") {
    const int interval = baseRow().fireInterval;
    const int fireTicks = 4 * interval + 1; // 5 shots
    PlayingWorld round;
    World &world = round.world;

    int shots = 0;
    bool hasRecoil = false;
    BrokenTicks written;
    for (int tick = 1; tick <= fireTicks + 2 * interval; ++tick) {
        UserCmd cmd{};
        cmd.yaw = 135.0f + 0.5f * static_cast<float>(tick);
        cmd.pitch = 80.0f + 0.25f * static_cast<float>(tick);
        cmd.buttons = tick <= fireTicks ? kButtonFire : std::uint16_t{0};
        advance(world, kShooter, cmd);

        shots += shotCount(world);
        const PlayerState &player = playerOf(world, kShooter);
        written.add(tick, !sameBytes(player.yaw, cmd.yaw) || !sameBytes(player.pitch, cmd.pitch));
        hasRecoil =
            hasRecoil || player.recoilOffset.pitch != 0.0f || player.recoilOffset.yaw != 0.0f;
    }
    REQUIRE(shots == 5);
    CAPTURE(written.firstTick);
    CHECK(written.count == 0);
    CHECK(hasRecoil);
}
