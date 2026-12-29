#include <doctest/doctest.h>

#include "signature.h"

#include <algorithm>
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
using namespace signature;

// The shooter is slot 0, Mast with the long rifle in hand, on its spawn point with the view at the
// west wall. "Tick F" is the first tick in which every condition of the zoom holds, and "tick S" is
// the tick of a shot (plan.md, Interface).

namespace {

// The half of a zoom-in.
constexpr Zoom kHalfway{kZoomInTicks / 2, false};

} // namespace

// Criterion A2 (PLAN 8 "Zoom"), and the worries "the scatter gun or the base weapon zooms" and "the
// zoom starts one tick early or late". Each row but the first two breaks one condition. The
// restored timers of a reload, a switch and a refire wait last longer than the row.
TEST_CASE("zoom: it needs every condition (table: 9 rows)") {
    constexpr int kLong = kZoomInTicks + 10;
    struct Row {
        std::string name;
        std::uint8_t character = mast();
        std::uint8_t hand = kSignatureSlot;
        bool button = true;
        int reloadTimer = 0;
        int switchTimer = 0;
        int refireTimer = 0;
        int ticks = kZoomInTicks + 1; // ticks F to F + kZoomInTicks
        Zoom zoom = kNoZoom;          // after the last tick
    };
    const std::vector<Row> rows = {
        {.name = "every condition holds", .zoom = kZoomed},
        {.name = "one tick short", .ticks = kZoomInTicks, .zoom = {1, false}},
        {.name = "the scatter gun", .character = bolt()},
        {.name = "the base weapon of Mast", .hand = kBaseSlot},
        {.name = "the base weapon and no character", .character = kNone, .hand = kBaseSlot},
        {.name = "no button", .button = false},
        {.name = "a reload runs", .reloadTimer = kLong},
        {.name = "a switch runs", .switchTimer = kLong},
        {.name = "the refire timer runs", .refireTimer = kLong},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        ArmedWorld round(row.character);
        World &world = round.world;
        takeInHand(world, row.hand);
        editPlayer(world, kShooter, [&row](PlayerState &player) {
            player.magazine[indexOf(row.hand)] = 1;
            player.reloadTimer = row.reloadTimer;
            player.switchTimer = row.switchTimer;
            player.pendingSlot = row.switchTimer > 0 ? kBaseSlot : std::uint8_t{0};
            player.refireTimer = row.refireTimer;
        });
        int activeTicks = 0;
        for (int n = 0; n < row.ticks; ++n) {
            advance(world, kShooter, row.button ? zoomCmd() : releasedCmd());
            activeTicks += zoomOf(world).active ? 1 : 0;
        }
        CHECK(zoomOf(world) == row.zoom);
        CHECK(activeTicks == (row.zoom.active ? 1 : 0));
    }
}

// Criterion A2, and the worries "the zoom starts one tick early or late", "the zoom-in time is a
// literal" and "a shot in the zoom-in time already uses spreadZoomed".
TEST_CASE("zoom: zoomTimer counts from kZoomInTicks to 0 and then the zoom is active and stays") {
    const WeaponRow rifle = longRifle();
    REQUIRE(rifle.spreadStill - rifle.spreadZoomed > 4.0f * kSpreadTolerance);
    ArmedWorld round(mast());
    World &world = round.world;
    readySignature(world);
    BrokenTicks wrongZoom;
    BrokenTicks wrongSpread;
    for (int n = 0; n <= kZoomInTicks + 20; ++n) { // tick F + n
        advance(world, kShooter, zoomCmd());
        wrongZoom.add(n, zoomOf(world) != zoomAfter(n, 0));
        const float spread = n < kZoomInTicks ? rifle.spreadStill : rifle.spreadZoomed;
        wrongSpread.add(n,
                        !isNear(currentSpread(world.state(), kShooter), spread, kSpreadTolerance));
    }
    CAPTURE(wrongZoom.firstTick);
    CHECK(wrongZoom.count == 0);
    CAPTURE(wrongSpread.firstTick);
    CHECK(wrongSpread.count == 0);
}

// Criteria A2 and R8, and the worries "the zoom stays on after a shot", "the zoom returns after the
// zoom-in time alone", "a quick release and press skips the refire wait" and "the return is
// measured from the end of the zoom and not from the shot".
TEST_CASE("zoom: a shot ends it and it returns after the fire interval plus the zoom-in time "
          "(table: 4 ways to hold the button)") {
    const int interval = longRifle().fireInterval;
    REQUIRE(interval > 2);
    struct Row {
        std::string name;
        int upFrom; // the button is up in the ticks S + upFrom to S + upTo
        int upTo;
        int first; // F, counted from S
    };
    const std::vector<Row> rows = {
        {"held", 0, -1, interval},
        {"up in tick S + 1", 1, 1, interval},
        {"up to the last tick of the wait", 1, interval - 1, interval},
        {"up for 3 ticks longer than the wait", 1, interval + 2, interval + 3},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        ArmedWorld round(mast());
        World &world = round.world;
        readySignature(world, kZoomed);
        advance(world, kShooter, zoomCmd(kButtonFire)); // tick S
        REQUIRE(shotCount(world) == 1);
        CHECK(zoomOf(world) == kNoZoom);
        BrokenTicks wrong;
        for (int n = 1; n <= row.first + kZoomInTicks; ++n) { // tick S + n
            const bool isUp = n >= row.upFrom && n <= row.upTo;
            advance(world, kShooter, isUp ? releasedCmd() : zoomCmd());
            wrong.add(n, zoomOf(world) != zoomAfter(n, row.first));
        }
        CAPTURE(wrong.firstTick);
        CHECK(wrong.count == 0);
    }
}

// Criterion R8, and the worries "the shot itself uses spreadStill because the zoom drops before it"
// and "a shot in the zoom-in time already uses spreadZoomed". The end point of the shot shows which
// spread it used. The zoom step comes before the shot of its tick (night choice 2), so a shot in
// the tick of the release is unzoomed.
TEST_CASE("zoom: a shot is a zoomed shot from tick F + kZoomInTicks on while the button is held "
          "(table: 5 shots)") {
    const WeaponRow rifle = longRifle();
    struct Row {
        int shotTick; // counted from F
        bool held;    // the zoom button, in the tick of the shot
        bool zoomed;
    };
    const std::vector<Row> rows = {
        {0, true, false},
        {kZoomInTicks - 1, true, false},
        {kZoomInTicks, true, true},
        {kZoomInTicks + 5, true, true},
        {kZoomInTicks + 5, false, false},
    };
    for (const Row &row : rows) {
        CAPTURE(row.shotTick);
        CAPTURE(row.held);
        ArmedWorld round(mast());
        World &world = round.world;
        readySignature(world);
        for (int n = 0; n < row.shotTick; ++n) {
            advance(world, kShooter, zoomCmd());
        }
        const WorldState before = world.state();
        const UserCmd cmd = row.held ? zoomCmd(kButtonFire) : wallFire();
        const glm::vec3 still = expectedEnd(world.map(), before, kShooter, cmd, rifle.spreadStill);
        const glm::vec3 zoomed =
            expectedEnd(world.map(), before, kShooter, cmd, rifle.spreadZoomed);
        REQUIRE(glm::distance(still, zoomed) > 4.0f * kPointTolerance);
        advance(world, kShooter, cmd);
        const glm::vec3 end = theEvent(world, EventType::Impact).pos2;
        CHECK(isNearPoint(end, row.zoomed ? zoomed : still));
        CHECK(zoomOf(world) == kNoZoom);
    }
}

// Criterion R8: with both buttons held from the start, each shot comes in the first tick in which a
// zoom-in could start.
TEST_CASE("zoom: with fire and zoom held every shot is unzoomed and the zoom never starts") {
    const WeaponRow rifle = longRifle();
    REQUIRE(rifle.magazine >= 3);
    ArmedWorld round(mast());
    World &world = round.world;
    readySignature(world);
    int shotsFired = 0;
    BrokenTicks zooming;
    for (int n = 0; n <= 2 * rifle.fireInterval; ++n) {
        const WorldState before = world.state();
        advance(world, kShooter, zoomCmd(kButtonFire));
        zooming.add(n, zoomOf(world) != kNoZoom);
        if (shotCount(world) == 0) {
            continue;
        }
        CAPTURE(n);
        CHECK(n == shotsFired * rifle.fireInterval);
        CHECK(isNearPoint(
            theEvent(world, EventType::Impact).pos2,
            expectedEnd(world.map(), before, kShooter, zoomCmd(kButtonFire), rifle.spreadStill)));
        ++shotsFired;
    }
    CHECK(shotsFired == 3);
    CAPTURE(zooming.firstTick);
    CHECK(zooming.count == 0);
}

// Criterion R9 (PLAN 8 "Spread"), and the worries "spreadZoomed replaces the whole spread and a
// jump shot is exact", "spreadZoomed is added to spreadStill", "the crouch factor is lost" and "the
// zoomed spread is 0 so a test of the crouch factor at rest passes on nothing": the last row is
// crouched and has a speed.
TEST_CASE("zoom: spreadZoomed replaces spreadStill only (table: 6 stances)") {
    const WeaponRow rifle = longRifle();
    struct Row {
        std::string name;
        float speed;
        bool grounded;
        bool crouched;
        float added; // to spreadStill or spreadZoomed
        float factor;
    };
    const std::vector<Row> rows = {
        {"at rest", 0.0f, true, false, 0.0f, 1.0f},
        {"full speed", kSpreadSpeedMax, true, false, rifle.spreadMove, 1.0f},
        {"in the air", 0.0f, false, false, rifle.spreadAir, 1.0f},
        {"in the air at full speed", kSpreadSpeedMax, false, false,
         rifle.spreadMove + rifle.spreadAir, 1.0f},
        {"crouched at rest", 0.0f, true, true, 0.0f, kCrouchSpreadFactor},
        {"crouched at full speed", kSpreadSpeedMax, true, true, rifle.spreadMove,
         kCrouchSpreadFactor},
    };
    ArmedWorld round(mast());
    readySignature(round.world);
    for (const Row &row : rows) {
        CAPTURE(row.name);
        WorldState state = round.world.state();
        PlayerState &player = state.players[static_cast<std::size_t>(kShooter)];
        player.velocity = {row.speed, 0.0f, 0.0f};
        player.grounded = row.grounded;
        player.crouched = row.crouched;
        player.zoomed = true;
        CHECK(isNear(currentSpread(state, kShooter), (rifle.spreadZoomed + row.added) * row.factor,
                     kSpreadTolerance));
        player.zoomed = false;
        player.zoomTimer = 1; // the last tick of a zoom-in
        CHECK(isNear(currentSpread(state, kShooter), (rifle.spreadStill + row.added) * row.factor,
                     kSpreadTolerance));
    }
}

// Criterion R9: the shots themselves. 60 single shots per row at the wall 512 units away, each from
// a restored state with no recoil.
TEST_CASE("zoom: zoomed shots stay in the disc of spreadZoomed and unzoomed shots leave it (table: "
          "3 rows)") {
    const WeaponRow rifle = longRifle();
    struct Row {
        std::string name;
        Zoom zoom;
        bool grounded;
        float spread;
    };
    const std::vector<Row> rows = {
        {"zoomed at rest", kZoomed, true, rifle.spreadZoomed},
        {"unzoomed at rest", kNoZoom, true, rifle.spreadStill},
        {"zoomed in the air", kZoomed, false, rifle.spreadZoomed + rifle.spreadAir},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        ArmedWorld round(mast());
        World &world = round.world;
        float largest = 0.0f;
        for (int shot = 1; shot <= 60; ++shot) {
            readySignature(world, row.zoom);
            place(world, kShooter, {-512.0f, 0.0f, row.grounded ? 24.0f : 174.0f}, row.grounded);
            advance(world, kShooter, row.zoom.active ? zoomCmd(kButtonFire) : wallFire());
            const GameEvent impact = theEvent(world, EventType::Impact);
            const glm::vec3 way = impact.pos2 - impact.pos;
            largest = std::max(largest, std::hypot(way.y, way.z) / std::abs(way.x));
        }
        CAPTURE(largest);
        CHECK(largest <= row.spread + 0.0005f);
        CHECK(largest >= row.spread * 0.8f);
    }
}

// Criterion R6, and the worries "the zoom stays on during a reload or a switch", "the zoom comes
// back at once after a reload or a switch" and "a stopped zoom-in keeps its progress". Each row
// runs from an active zoom and from the middle of a zoom-in. Tick 0 breaks a condition, and tick
// `first` is the next one in which all hold.
TEST_CASE(
    "zoom: a release and a reload and a switch end it at once and it starts from zero (table: "
    "4 ways from 2 states)") {
    const WeaponRow rifle = longRifle();
    struct Row {
        std::string name;
        int magazine;
        UserCmd start;  // the command of tick 0
        int switchBack; // the tick that asks for slot 2, 0 = none
        int first;
        bool (*isBroken)(const PlayerState &); // after tick 0
    };
    const std::vector<Row> rows = {
        {"the button is released", rifle.magazine, releasedCmd(), 0, 1,
         [](const PlayerState &player) { return (player.lastButtons & kButtonZoom) == 0; }},
        {"a reload by key", 1, zoomCmd(kButtonReload), 0, rifle.reloadTicks,
         [](const PlayerState &player) { return player.reloadTimer > 0; }},
        {"a reload by itself", 0, zoomCmd(kButtonFire), 0, rifle.reloadTicks,
         [](const PlayerState &player) { return player.reloadTimer > 0; }},
        {"a switch and the switch back", rifle.magazine, asking(kBaseSlot, zoomCmd()), kSwitchTicks,
         2 * kSwitchTicks, [](const PlayerState &player) { return player.switchTimer > 0; }},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        for (const Zoom &from : {kZoomed, kHalfway}) {
            CAPTURE(from);
            ArmedWorld round(mast());
            World &world = round.world;
            readySignature(world, from);
            editPlayer(world, kShooter, [&row](PlayerState &player) {
                player.magazine[indexOf(kSignatureSlot)] = row.magazine;
            });
            advance(world, kShooter, row.start);
            REQUIRE(row.isBroken(playerOf(world, kShooter)));
            CHECK(zoomOf(world) == kNoZoom);
            BrokenTicks wrong;
            for (int n = 1; n <= row.first + kZoomInTicks; ++n) {
                const bool asksBack = row.switchBack > 0 && n == row.switchBack;
                advance(world, kShooter, asksBack ? asking(kSignatureSlot, zoomCmd()) : zoomCmd());
                wrong.add(n, zoomOf(world) != zoomAfter(n, row.first));
            }
            CAPTURE(wrong.firstTick);
            CHECK(wrong.count == 0);
        }
    }
}

// Criterion R7, and the worries "a reload key with a full magazine ends the zoom" and "a request
// for the slot in hand ends the zoom". With no shot left, fire and the reload key do nothing (PLAN
// 8, "Ammo and reload").
TEST_CASE("zoom: what starts no reload and no switch does not end it (table: 7 ways from 2 "
          "states)") {
    constexpr int kTicks = 4;
    REQUIRE(kHalfway.timer > kTicks);
    UserCmd forward = zoomCmd();
    forward.forward = 1.0f;
    struct Row {
        std::string name;
        UserCmd cmd;
        bool (*happened)(const PlayerState &);
        bool hasAmmo = true; // false: the magazine and the reserve of the rifle are empty
    };
    const std::vector<Row> rows = {
        {"a reload key with a full magazine", zoomCmd(kButtonReload),
         [](const PlayerState &player) { return (player.lastButtons & kButtonReload) != 0; }},
        {"a request for the slot in hand", asking(kSignatureSlot, zoomCmd()),
         [](const PlayerState &player) { return player.weaponSlot == kSignatureSlot; }},
        {"a jump", zoomCmd(kButtonJump),
         [](const PlayerState &player) { return !player.grounded; }},
        {"a crouch", zoomCmd(kButtonCrouch),
         [](const PlayerState &player) { return player.crouched; }},
        {"a step forward", forward,
         [](const PlayerState &player) { return glm::length(player.velocity) > 1.0f; }},
        {"fire with no shot left", zoomCmd(kButtonFire),
         [](const PlayerState &player) { return (player.lastButtons & kButtonFire) != 0; }, false},
        {"a reload key with no shot left", zoomCmd(kButtonReload),
         [](const PlayerState &player) { return (player.lastButtons & kButtonReload) != 0; },
         false},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        for (const Zoom &from : {kZoomed, kHalfway}) {
            CAPTURE(from);
            ArmedWorld round(mast());
            World &world = round.world;
            readySignature(world, from);
            if (!row.hasAmmo) {
                setCounts(world, {fullAmmo(baseRow()), {0, 0}});
            }
            for (int n = 1; n <= kTicks; ++n) {
                CAPTURE(n);
                advance(world, kShooter, row.cmd);
                CHECK(zoomOf(world) == (from.active ? kZoomed : Zoom{from.timer - n, false}));
                CHECK(shotCount(world) == 0);
            }
            CHECK(row.happened(playerOf(world, kShooter)));
            CHECK(reloadTimerOf(world) == 0);
            CHECK(handsOf(world) == Hands{0, 0, kSignatureSlot});
        }
    }
}

// Criterion R10 (PLAN 8 "Zoom"), and the worry "zoom slows the player".
TEST_CASE("zoom: it does not slow movement (200 ticks with and without the button)") {
    ArmedWorld plain(mast());
    ArmedWorld zooming(mast());
    readySignature(plain.world);
    readySignature(zooming.world);
    int zoomedTicks = 0;
    float topSpeed = 0.0f;
    BrokenTicks differing;
    for (int tick = 1; tick <= 200; ++tick) {
        UserCmd cmd{};
        cmd.yaw = static_cast<float>(tick);
        cmd.forward = 1.0f;
        cmd.right = tick % 60 < 30 ? 1.0f : -1.0f;
        cmd.buttons = tick % 70 == 69 ? kButtonJump : std::uint16_t{0};
        advance(plain.world, kShooter, cmd);
        cmd.buttons = static_cast<std::uint16_t>(cmd.buttons | kButtonZoom);
        advance(zooming.world, kShooter, cmd);
        differing.add(tick, !hasSameMotion(playerOf(plain.world, kShooter),
                                           playerOf(zooming.world, kShooter)));
        zoomedTicks += zoomOf(zooming.world).active ? 1 : 0;
        topSpeed = std::max(topSpeed, glm::length(playerOf(zooming.world, kShooter).velocity));
    }
    CHECK(zoomedTicks == 200 - kZoomInTicks);
    CHECK(topSpeed > 200.0f);
    CAPTURE(differing.firstTick);
    CHECK(differing.count == 0);
}

// Criterion R11 (decision 78, night choice 4), and the worry "the button in Freeze starts the
// zoom-in time".
TEST_CASE("zoom: Freeze ignores the button and RoundEnd accepts it") {
    SUBCASE("Freeze") {
        MatchConfig config = configOf(mast());
        config.freezeTicks = kZoomInTicks + 10;
        const MapData map = arena();
        World world;
        loadWorld(world, map, config);
        readySignature(world);
        BrokenTicks wrong;
        for (int n = 1; n <= config.freezeTicks; ++n) {
            advance(world, kShooter, zoomCmd());
            REQUIRE(world.state().phase == MatchPhase::Freeze);
            wrong.add(n, zoomOf(world) != kNoZoom);
        }
        CAPTURE(wrong.firstTick);
        CHECK(wrong.count == 0);
        for (int n = 0; n <= kZoomInTicks; ++n) {
            CAPTURE(n);
            advance(world, kShooter, zoomCmd());
            REQUIRE(world.state().phase == MatchPhase::Playing);
            CHECK(zoomOf(world) == zoomAfter(n, 0));
        }
    }

    SUBCASE("RoundEnd") {
        ArmedWorld round(mast());
        World &world = round.world;
        REQUIRE(world.config().roundEndTicks > kZoomInTicks + 1);
        readySignature(world);
        winRound(world, kTeamA);
        for (int n = 0; n <= kZoomInTicks; ++n) {
            CAPTURE(n);
            advance(world, kShooter, zoomCmd());
            REQUIRE(world.state().phase == MatchPhase::RoundEnd);
            CHECK(zoomOf(world) == zoomAfter(n, 0));
        }
    }
}

// Criterion R11 (night choice 5), and the worry "a dead player stays zoomed". The victim holds the
// button. A lower slot acts first, so the victim dies before its own step and after it.
TEST_CASE("zoom: a death ends it in the tick of the death (both slots as the victim and from 2 "
          "states)") {
    for (const int victim : {kTarget, kShooter}) {
        CAPTURE(victim);
        const int attacker = victim == kTarget ? kShooter : kTarget;
        for (const Zoom &from : {kZoomed, kHalfway}) {
            CAPTURE(from);
            ArmedWorld round(mast(), mast());
            World &world = round.world;
            placeOnGround(world, kShooter, kNearShooter);
            placeOnGround(world, kTarget, kNearTarget);
            takeInHand(world, kBaseSlot, attacker);
            readySignature(world, from, victim);
            setHealth(world, victim, 1);
            Commands cmds{};
            cmds[static_cast<std::size_t>(attacker)] =
                shotCmd(world, attacker, targetPoint(world, victim, HitZone::Body));
            cmds[static_cast<std::size_t>(victim)] = zoomCmd();
            world.tick(cmds);
            REQUIRE_FALSE(playerOf(world, victim).alive);
            CHECK(zoomOf(world, victim) == kNoZoom);
            for (int n = 0; n <= kZoomInTicks; ++n) {
                advance(world, victim, zoomCmd());
            }
            CHECK(zoomOf(world, victim) == kNoZoom);
        }
    }
}

// Criterion R12 (PLAN 11, decision 157), and the worry "the zoom or its timer survives the round
// start". The first tick of the round is a Freeze tick, which has no zoom step: only the reset can
// clear the fields.
TEST_CASE("round start: the zoom and its timer are reset (both slots from 2 states)") {
    MatchConfig config = configOf(mast(), mast());
    config.freezeTicks = kFreeze;
    config.roundEndTicks = kRoundEnd;
    const MapData map = arena();
    for (const Zoom &from : {kZoomed, kHalfway}) {
        CAPTURE(from);
        World world;
        loadWorld(world, map, config);
        playRound(world, kTeamA);
        for (const int slot : {kShooter, kTarget}) {
            readySignature(world, from, slot);
        }
        advanceAll(world, zoomCmd());
        REQUIRE(world.state().phase == MatchPhase::Freeze);
        REQUIRE(world.state().phaseTimer == 1);
        for (const int slot : {kShooter, kTarget}) {
            CAPTURE(slot);
            REQUIRE(playerOf(world, slot).alive);
            CHECK(zoomOf(world, slot) == kNoZoom);
        }
    }
}
