#include <doctest/doctest.h>

#include "signature.h"

#include "render/camera.h"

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

// Criterion A3 (PLAN 8 "Time-to-kill targets", PLAN 14), and the worries "the head hit fails
// through a shield of 50", "the body hit kills" and "the rifle test passes near and fails at long
// range". The numbers 100, 50, one head hit and two body hits are the requirement. Each shot starts
// from a restored state with no recoil.
TEST_CASE("long rifle: one head hit kills also through a shield of 50 and only the second body hit "
          "does (table: near and near with zoom and long range with zoom)") {
    struct Row {
        std::string name;
        float distance;
        bool zoomed;
    };
    const std::vector<Row> rows = {
        {"near", 96.0f, false},
        {"near with zoom", 96.0f, true},
        {"long range with zoom", 6000.0f, true},
    };
    const MapData map = rangeMap(6400.0f);
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World world;
        startPlaying(world, map, configOf(mast()));
        placeOnGround(world, kShooter, {-row.distance * 0.5f, 0.0f, 24.0f});
        placeOnGround(world, kTarget, {row.distance * 0.5f, 0.0f, 24.0f});
        idle(world, 1);
        const WorldState start = world.state();
        const Zoom zoom = row.zoomed ? kZoomed : kNoZoom;
        const std::uint16_t button = row.zoomed ? kButtonZoom : std::uint16_t{0};
        // One shot from a ready state. The target keeps its health.
        const auto shoot = [&world, &zoom, button](HitZone zone) {
            readySignature(world, zoom);
            advance(world, kShooter,
                    fireAt(eyeOf(world, kShooter), targetPoint(world, kTarget, zone), button));
            REQUIRE(theEvent(world, EventType::Damage).zone == zone);
        };

        for (const std::int32_t shield : {0, 50}) {
            CAPTURE(shield);
            world.restoreState(start);
            setHealth(world, kTarget, 100, shield);
            shoot(HitZone::Head);
            CHECK_FALSE(playerOf(world, kTarget).alive);
            CHECK(theEvent(world, EventType::Death).zone == HitZone::Head);
        }

        world.restoreState(start);
        setHealth(world, kTarget, 100);
        shoot(HitZone::Body);
        CHECK(playerOf(world, kTarget).alive);
        CHECK(playerOf(world, kTarget).health > 0);
        CHECK(eventsOf(world, EventType::Death).empty());
        CHECK(2.0f * theEvent(world, EventType::Damage).amount >= 100.0f);
        shoot(HitZone::Body);
        CHECK_FALSE(playerOf(world, kTarget).alive);
        CHECK(eventsOf(world, EventType::Death).size() == 1U);
    }
}

// Criterion R15 (PLAN 8 and 14), and the worry "the scatter gun or the base weapon zooms".
TEST_CASE("tables: pelletCount and zoomFov and spreadZoomed are valid in every weapon row") {
    for (std::size_t id = 0; id < weaponTable().size(); ++id) {
        CAPTURE(id);
        const WeaponRow &row = weaponTable()[id];
        CHECK(row.pelletCount >= 1);
        CHECK(row.spreadZoomed >= 0.0f);
        CHECK(row.zoomFov >= 0.0f);
        CHECK(row.zoomFov < kDefaultHorizontalFov);
    }
    CHECK(baseRow().pelletCount == 1);
    CHECK(baseRow().zoomFov == 0.0f);
    CHECK(scatterGun().pelletCount > 1);
    CHECK(scatterGun().zoomFov == 0.0f);
    CHECK(longRifle().pelletCount == 1);
    CHECK(longRifle().zoomFov > 0.0f);
    CHECK(longRifle().spreadZoomed < longRifle().spreadStill);
    CHECK(kZoomInTicks > 0);
}
