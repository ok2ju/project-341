#include <doctest/doctest.h>

#include "shots.h"

#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace rounds;
using namespace shots;

namespace {

// A hit distance of the range rows of plan.md, from the eye to the hit point.
struct Range {
    std::string name;
    float wanted;       // the hit distance that the row sets up
    float least, most;  // the limits that plan.md gives the row
    float factor;       // the falloff factor at that distance
    bool assertsDamage; // false: one unit of distance can change `d` by 1, so only the hits count
};

std::vector<Range> rangeRows(const WeaponRow &row) {
    const float middle = (row.falloffStart + row.falloffEnd) * 0.5f;
    return {
        {"close", 192.0f, 128.0f, 256.0f, 1.0f, true},
        {"falloffStart", row.falloffStart - 0.5f, row.falloffStart - 1.0f, row.falloffStart, 1.0f,
         true},
        {"halfway", middle, middle - 1.0f, middle + 1.0f, (1.0f + row.falloffMin) * 0.5f, false},
        {"falloffEnd", row.falloffEnd + 0.5f, row.falloffEnd, row.falloffEnd + 1.0f, row.falloffMin,
         true},
    };
}

// The distance from the eye of a standing shooter to the point where its ray toward the aim point
// of `zone` enters the box of that zone. The standing target is `gap` units east of the shooter,
// on the same floor.
float hitDistance(HitZone zone, float gap) {
    PlayerState target;
    target.origin = glm::vec3(gap, 0.0f, 0.0f);
    const glm::vec3 eye(0.0f, 0.0f, eyeHeight(false));
    const glm::vec3 direction = glm::normalize(target.origin + aimPoint(zone, false) - eye);
    const std::optional<glm::vec3> hit = entryPoint(eye, direction, target, zone);
    REQUIRE(hit.has_value());
    return glm::distance(eye, *hit);
}

// The gap that gives the hit distance `wanted`. The hit distance grows with the gap, one for one
// but for the slope of the ray.
float gapFor(HitZone zone, float wanted) {
    float gap = wanted;
    for (int i = 0; i < 8; ++i) {
        gap += wanted - hitDistance(zone, gap);
    }
    return gap;
}

int hitsToKill(int damage) { return (kFullHealth + damage - 1) / damage; }

// One body shot at close range at a target that was restored with `shield` and `health`. Returns
// the Damage event.
GameEvent bodyShot(World &world, const MapData &map, int32_t shield, int32_t health) {
    startPlaying(world, map, neutralMatchConfig());
    placeDuel(world);
    editPlayer(world, kTarget, [shield, health](PlayerState &player) {
        player.shield = shield;
        player.health = health;
    });
    shootAt(world, kShooter, targetPoint(world, kTarget, HitZone::Body));
    return theEvent(world, EventType::Damage);
}

} // namespace

// Criterion A1 (PLAN 8 and 11, decisions 122 and 123): each row fires one shot from a restored
// state and derives the hits to kill from the damage of that shot. The falloff distance runs from
// the eye to the hit point: the rows at `falloffStart` and `falloffEnd` stand within one unit of
// the edge, on the side that plan.md names.
TEST_CASE("damage: hits to kill by zone and range") {
    const WeaponRow row = baseRow();
    const MapData map = rangeMap(row.falloffEnd + 512.0f);
    const glm::vec3 shooterSpot = spawnOrigin(map, kShooter, 0);

    for (const Range &range : rangeRows(row)) {
        for (const HitZone zone : {HitZone::Body, HitZone::Head, HitZone::Legs}) {
            const std::string rowName = range.name + " " + name(zone);
            CAPTURE(rowName);
            const float gap = gapFor(zone, range.wanted);
            const float distance = hitDistance(zone, gap);
            CAPTURE(distance);
            REQUIRE(distance > range.least);
            REQUIRE(distance < range.most);

            World world;
            startPlaying(world, map, neutralMatchConfig());
            placeOnGround(world, kShooter, shooterSpot);
            placeOnGround(world, kTarget, shooterSpot + glm::vec3(gap, 0.0f, 0.0f));
            shootAt(world, kShooter, targetPoint(world, kTarget, zone));

            const GameEvent damage = theEvent(world, EventType::Damage);
            const int d = static_cast<int>(damage.amount);
            REQUIRE(d > 0);
            CHECK(static_cast<float>(d) == damage.amount);
            CHECK(int{damage.player} == kTarget);
            CHECK(playerOf(world, kTarget).health == kFullHealth - d);

            const float expected = expectedDamage(row, range.factor, zone);
            CHECK(hitsToKill(d) == hitsToKill(static_cast<int>(expected)));
            if (range.assertsDamage) {
                CHECK(damage.amount == expected);
                CHECK(damage.zone == zone);
            }
            // The literals of PLAN 8: 5 body hits or 3 head hits, and no kill with one head shot.
            if (range.name == "close" && zone == HitZone::Body) {
                CHECK(hitsToKill(d) == 5);
            }
            if (range.name == "close" && zone == HitZone::Head) {
                CHECK(hitsToKill(d) == 3);
                CHECK(d < kFullHealth);
            }
        }
    }
}

// Criterion A3 (PLAN 8 steps 5 and 6, decisions 131 and 235): the shield loses min(shield, d) and
// health loses the rest. `d` is the damage of one body shot, read from a first shot.
TEST_CASE("damage: the shield absorbs before health") {
    const MapData map = arena();
    World world;
    const int32_t d = static_cast<int32_t>(bodyShot(world, map, 0, kFullHealth).amount);
    REQUIRE(d > 5);
    REQUIRE(d < kFullHealth);

    struct Row {
        std::string name;
        int32_t shield, health;           // restored
        int32_t shieldAfter, healthAfter; // after the shot
        bool aliveAfter;
    };
    const std::vector<Row> rows = {
        {"no shield", 0, kFullHealth, 0, kFullHealth - d, true},
        {"the shield holds more than d", d + 5, kFullHealth, 5, kFullHealth, true},
        {"the shield holds less than d", d - 5, kFullHealth, 0, kFullHealth - 5, true},
        {"shield and health hold d together", 5, d - 5, 0, 0, false},
        {"shield and health hold d and 1", 5, d - 4, 0, 1, true},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const GameEvent damage = bodyShot(world, map, row.shield, row.health);
        const PlayerState &target = playerOf(world, kTarget);
        CHECK(damage.amount == static_cast<float>(d));
        CHECK(target.shield == row.shieldAfter);
        CHECK(target.health == row.healthAfter);
        CHECK(target.alive == row.aliveAfter);
    }
}

// Criterion R4 (PLAN 8 step 1, decisions 22 and 131): the falloff rule and the rounding, on rows
// that the test builds. The base row cannot show them: its values give whole numbers. Each
// unrounded value here is at least 0.1 from a whole number, or exact in a float.
TEST_CASE("damage: traceDamage follows the falloff line and rounds down") {
    struct Row {
        std::string name;
        int32_t damage;
        float falloffStart, falloffEnd, falloffMin;
        float headMultiplier, legMultiplier;
        float distance;
        HitZone zone;
        int32_t expected;
    };
    const std::vector<Row> rows = {
        // 20 x 0.6 x 0.85 = 10.2
        {"the fraction rounds down", 20, 100.0f, 200.0f, 0.6f, 2.0f, 0.85f, 300.0f, HitZone::Legs,
         10},
        {"at falloffStart the factor is 1", 42, 128.0f, 384.0f, 0.5f, 2.0f, 0.85f, 128.0f,
         HitZone::Body, 42},
        // 42 x 0.875 = 36.75
        {"a quarter of the way", 42, 128.0f, 384.0f, 0.5f, 2.0f, 0.85f, 192.0f, HitZone::Body, 36},
        // 42 x 0.625 = 26.25
        {"three quarters of the way", 42, 128.0f, 384.0f, 0.5f, 2.0f, 0.85f, 320.0f, HitZone::Body,
         26},
        {"at falloffEnd the factor is falloffMin", 42, 128.0f, 384.0f, 0.5f, 2.0f, 0.85f, 384.0f,
         HitZone::Body, 21},
        {"twice falloffEnd", 42, 128.0f, 384.0f, 0.5f, 2.0f, 0.85f, 768.0f, HitZone::Body, 21},
        {"falloffEnd equal to falloffStart", 20, 100.0f, 100.0f, 0.5f, 2.0f, 0.85f, 1000.0f,
         HitZone::Body, 20},
        {"falloffEnd under falloffStart", 20, 200.0f, 100.0f, 0.5f, 2.0f, 0.85f, 1000.0f,
         HitZone::Body, 20},
        {"headMultiplier 1.0: Head equals Body", 42, 128.0f, 384.0f, 0.5f, 1.0f, 0.85f, 0.0f,
         HitZone::Head, 42},
        {"the zone None equals Body", 42, 128.0f, 384.0f, 0.5f, 2.0f, 0.85f, 0.0f, HitZone::None,
         42},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        // The fields are set by name, so that a later column of the table changes nothing here.
        WeaponRow weapon = baseRow();
        weapon.kind = WeaponKind::Hitscan;
        weapon.damage = row.damage;
        weapon.falloffStart = row.falloffStart;
        weapon.falloffEnd = row.falloffEnd;
        weapon.falloffMin = row.falloffMin;
        weapon.headMultiplier = row.headMultiplier;
        weapon.legMultiplier = row.legMultiplier;
        CHECK(traceDamage(weapon, row.distance, row.zone) == row.expected);
    }
}

// Criterion R7 (ADR 6.9, PLAN 8): row 0 of the table is the base weapon, and its values can fire
// and deal damage.
TEST_CASE("damage: the base row is a hitscan weapon with usable values") {
    REQUIRE_FALSE(weaponTable().empty());
    const WeaponRow row = baseRow();
    CHECK(row.kind == WeaponKind::Hitscan);
    CHECK(row.damage > 0);
    CHECK(row.fireInterval > 0);
    CHECK(row.falloffMin > 0.0f);
    CHECK(row.falloffMin <= 1.0f);
    CHECK(row.headMultiplier >= 1.0f);
}
