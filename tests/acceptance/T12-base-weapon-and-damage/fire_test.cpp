#include <doctest/doctest.h>

#include "shots.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace rounds;
using namespace shots;

namespace {

// The view of slot 0 toward the north wall of the arena. No player stands on that line.
const float kWallYaw = 90.0f;

std::string text(const std::vector<int> &values) {
    std::string result;
    for (const int value : values) {
        result += result.empty() ? "" : " ";
        result += std::to_string(value);
    }
    return result;
}

} // namespace

// Criterion A6 (PLAN 8 Firing): fire is ignored outside Playing. Slot 0 holds fire on every tick
// from its spawn point, where its level view meets the head box of slot 5.
TEST_CASE("fire: fire is ignored outside Playing") {
    const int phaseTicks = 5; // test input: `freezeTicks` and `roundEndTicks`
    struct Row {
        std::string name;
        MatchPhase phase;
        int ticks;
    };
    const std::vector<Row> rows = {
        {"Freeze", MatchPhase::Freeze, phaseTicks},
        {"RoundEnd", MatchPhase::RoundEnd, phaseTicks},
        {"MatchEnd", MatchPhase::MatchEnd, 3},
    };
    const MapData map = arena();
    const UserCmd fire = fireAlong(0.0f);

    for (const Row &row : rows) {
        CAPTURE(row.name);
        MatchConfig config = neutralMatchConfig();
        config.freezeTicks = row.phase == MatchPhase::Freeze ? phaseTicks : 0;
        config.roundEndTicks = phaseTicks;
        World world;
        loadWorld(world, map, config);
        if (row.phase != MatchPhase::Freeze) {
            // Restored with both players alive.
            enterPlaying(world);
            WorldState state = world.state();
            state.phase = row.phase;
            state.phaseTimer = 0;
            state.lastResult = RoundResult::Draw;
            world.restoreState(state);
        }
        for (int tick = 1; tick <= row.ticks; ++tick) {
            CAPTURE(tick);
            advance(world, kShooter, fire);
            REQUIRE(world.state().phase == row.phase);
            CHECK(shotEventCount(world) == 0U);
            CHECK(playerOf(world, kTarget).health == kFullHealth);
            if (row.phase == MatchPhase::MatchEnd) {
                CHECK(world.events().empty());
            }
        }
        if (row.phase == MatchPhase::Freeze) {
            // The first Playing tick after the freeze fires.
            advance(world, kShooter, fire);
            REQUIRE(world.state().phase == MatchPhase::Playing);
            CHECK(eventCount(world, EventType::WeaponFire, kShooter) == 1);
            CHECK(eventsOf(world, EventType::Impact).size() == 1U);
            CHECK(eventCount(world, EventType::Damage, kTarget) == 1);
            CHECK(playerOf(world, kTarget).health < kFullHealth);
        }
    }

    // Control: the same command in Playing fires and hits.
    World world;
    startPlaying(world, map, neutralMatchConfig());
    advance(world, kShooter, fire);
    CHECK(eventTypes(world) == "WeaponFire Impact Damage");
    CHECK(playerOf(world, kTarget).health < kFullHealth);
}

// Criterion R1 (PLAN 8 Firing, decisions 129 and 131): a shot in tick T allows the next shot in
// tick T + fireInterval. The timer also counts down in Freeze. Slot 0 shoots at a wall from its
// spawn point, from the first tick of the round on.
TEST_CASE("fire: the refire timer allows one shot per fireInterval") {
    const int32_t interval = baseRow().fireInterval;
    REQUIRE(interval >= 3); // the row "released" needs a tick between two shots

    struct Row {
        std::string name;
        int freezeTicks;
        int32_t refireTimer;      // restored before the first tick
        int releasedTick;         // the tick without fire, or 0
        int ticks;                // from the first tick of the round
        std::vector<int> shotsAt; // the `roundTimer` of each tick with a WeaponFire
    };
    const std::vector<Row> rows = {
        {"fire held for 3 intervals", 0, 0, 0, 3 * interval, {1, 1 + interval, 1 + 2 * interval}},
        {"released on tick 2", 0, 0, 2, 1 + interval, {1, 1 + interval}},
        // Tick 1 brings the timer to 1 and tick 2 brings it to 0.
        {"restored refireTimer 2", 0, 2, 0, 3, {2}},
        // A shot in Freeze has the roundTimer 0.
        {"the timer counts down in Freeze", 3, 3, 0, 4, {1}},
    };
    const MapData map = arena();
    for (const Row &row : rows) {
        CAPTURE(row.name);
        MatchConfig config = neutralMatchConfig();
        config.freezeTicks = row.freezeTicks;
        World world;
        loadWorld(world, map, config);
        editPlayer(world, kShooter,
                   [&row](PlayerState &player) { player.refireTimer = row.refireTimer; });

        std::vector<int> shotsAt;
        int lastShotTick = -1;
        for (int tick = 1; tick <= row.ticks; ++tick) {
            CAPTURE(tick);
            UserCmd cmd = fireAlong(kWallYaw);
            if (tick == row.releasedTick) {
                cmd.buttons = 0;
            }
            advance(world, kShooter, cmd);
            const int fired = eventCount(world, EventType::WeaponFire, kShooter);
            REQUIRE(fired <= 1);
            if (fired == 1) {
                shotsAt.push_back(world.state().roundTimer);
                lastShotTick = tick;
                CHECK(playerOf(world, kShooter).refireTimer == interval);
            } else if (tick == lastShotTick + 1) {
                CHECK(playerOf(world, kShooter).refireTimer == interval - 1);
            }
        }
        CHECK(text(shotsAt) == text(row.shotsAt));
    }
}

// Criterion R2 (PLAN 5, PLAN 8 Firing, ADR 6.7): a shot starts at the eye, runs along the view of
// the command with the pitch clamped to 89, and emits WeaponFire and Impact. No player stands on
// the line, so the end point is the end of a ray against the map.
TEST_CASE("fire: a shot at a wall emits WeaponFire and Impact from the eye") {
    struct Row {
        std::string name;
        bool crouched;
        float pitch;     // of the command
        float shotPitch; // of the shot
        bool solo;
    };
    const std::vector<Row> rows = {
        {"standing", false, 10.0f, 10.0f, false},
        {"crouched", true, 10.0f, 10.0f, false},
        // With pitch 120 the ray would go west. With 89 it meets the ceiling east of the shooter.
        {"a pitch of 120 shoots as 89", false, 120.0f, 89.0f, false},
        {"solo with slot 0 alone", false, 10.0f, 10.0f, true},
    };
    const MapData map = arena();
    const glm::vec3 spot(0.0f, 0.0f, 24.0f);
    for (const Row &row : rows) {
        CAPTURE(row.name);
        MatchConfig config = neutralMatchConfig();
        config.solo = row.solo;
        World world;
        startPlaying(world, map, config);
        placeOnGround(world, kShooter, spot, row.crouched);

        advance(world, kShooter,
                fireAlong(kWallYaw, row.pitch, row.crouched ? kButtonCrouch : std::uint16_t{0}));

        REQUIRE(playerOf(world, kShooter).crouched == row.crouched);
        const glm::vec3 eye = eyeOf(world, kShooter); // after the tick
        const glm::vec3 to = eye + viewForward(kWallYaw, row.shotPitch) * kShotRange;
        const Trace ray = traceBox(map, eye, to, glm::vec3(0.0f), glm::vec3(0.0f));
        REQUIRE(ray.fraction < 1.0f);
        // The standing rows end on the north wall at Y 1024, the pitch row on the ceiling at Z 512.
        const float surface = row.shotPitch < 45.0f ? ray.end.y - 1024.0f : ray.end.z - 512.0f;
        REQUIRE(isNear(surface, 0.0f, kPointTolerance));

        CHECK(eventTypes(world) == "WeaponFire Impact");
        checkEvent(theEvent(world, EventType::WeaponFire),
                   {.type = EventType::WeaponFire,
                    .player = static_cast<uint8_t>(kShooter),
                    .param = kBaseWeapon,
                    .pos = eye});
        checkEvent(theEvent(world, EventType::Impact), {.type = EventType::Impact,
                                                        .player = static_cast<uint8_t>(kShooter),
                                                        .other = kNone,
                                                        .param = kBaseWeapon,
                                                        .pos = eye,
                                                        .pos2 = ray.end});
    }
}

// Criterion R2 (ADR 6.7): the four events of a shot that kills, in their order, each with the
// fields of the Interface. A field that ADR 6.7 does not list keeps its default.
TEST_CASE("fire: a shot that kills emits its four events in order") {
    struct Row {
        std::string name;
        bool crouched; // the shooter
    };
    const WeaponRow weapon = baseRow();
    const MapData map = arena();
    for (const Row &row : {Row{"standing", false}, Row{"crouched", true}}) {
        CAPTURE(row.name);
        World world;
        startPlaying(world, map, neutralMatchConfig());
        placeOnGround(world, kShooter, kShooterSpot, row.crouched);
        placeOnGround(world, kTarget, kTargetSpot);
        editPlayer(world, kTarget, [](PlayerState &player) { player.health = 1; });
        const PlayerState target = playerOf(world, kTarget);
        const UserCmd cmd = shotCmd(world, kShooter, targetPoint(world, kTarget, HitZone::Body));

        advance(world, kShooter, cmd);

        REQUIRE(playerOf(world, kShooter).crouched == row.crouched);
        const glm::vec3 eye = eyeOf(world, kShooter); // after the tick
        const std::optional<glm::vec3> hit =
            entryPoint(eye, viewForward(cmd.yaw, cmd.pitch), target, HitZone::Body);
        REQUIRE(hit.has_value());
        REQUIRE(glm::distance(eye, *hit) < weapon.falloffStart);
        const auto shooter = static_cast<uint8_t>(kShooter);
        const auto victim = static_cast<uint8_t>(kTarget);

        // The last enemy died, so the round ends in this tick.
        CHECK(eventTypes(world) == "WeaponFire Impact Damage Death MatchPhase");
        checkEvent(
            theEvent(world, EventType::WeaponFire),
            {.type = EventType::WeaponFire, .player = shooter, .param = kBaseWeapon, .pos = eye});
        checkEvent(theEvent(world, EventType::Impact), {.type = EventType::Impact,
                                                        .player = shooter,
                                                        .other = victim,
                                                        .param = kBaseWeapon,
                                                        .pos = eye,
                                                        .pos2 = *hit});
        checkEvent(theEvent(world, EventType::Damage),
                   {.type = EventType::Damage,
                    .player = victim,
                    .other = shooter,
                    .zone = HitZone::Body,
                    .amount = expectedDamage(weapon, 1.0f, HitZone::Body),
                    .pos = *hit});
        checkEvent(theEvent(world, EventType::Death), {.type = EventType::Death,
                                                       .player = victim,
                                                       .other = shooter,
                                                       .param = kBaseWeapon,
                                                       .zone = HitZone::Body});
    }
}
