#include <doctest/doctest.h>

#include "shots.h"

#include <optional>
#include <string>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace rounds;
using namespace shots;

namespace {

// One ray against one target. The shooter stands on the floor, so its eye is fixed. The target is
// placed where the ray needs it, on the floor or in the air: slot 5 moves after slot 0 shoots.
struct ZoneRow {
    std::string name;
    bool crouched; // the target
    glm::vec3 eye; // of the shooter, relative to the origin of the target
    glm::vec3 aim; // a second point of the ray, relative to the origin of the target
    HitZone zone;  // None: no player is hit
};

// A level ray along +X at the offset `y` and the height `z`. The eye is 32 units in front of the
// body box.
ZoneRow levelRow(const std::string &name, bool crouched, float y, float z, HitZone zone) {
    const float eyeX = hitVolumes(false).bodyMins.x - 32.0f;
    return {name, crouched, {eyeX, y, z}, {0.0f, y, z}, zone};
}

// The rows of criterion A2. Every ray keeps at least 1 unit from the edges of the volume that it
// tests and from the leg split.
std::vector<ZoneRow> zoneRows() {
    const HitVolumes stand = hitVolumes(false);
    const HitVolumes crouch = hitVolumes(true);
    const glm::vec3 head = (stand.headMins + stand.headMaxs) * 0.5f;
    const glm::vec3 lowHead = (crouch.headMins + crouch.headMaxs) * 0.5f;

    // Enters the west face of the body box 2 units under the leg split and rises through the
    // centre of the head box.
    const glm::vec3 lowEntry(stand.bodyMins.x, 0.0f, stand.legSplitZ - 2.0f);
    const glm::vec3 eyeBelow = lowEntry + (lowEntry - head) * (32.0f / (head.x - lowEntry.x));

    // Enters the west face of the body box 1 unit over the leg split and falls 1 unit per 2 units
    // of way, so it leaves the box under the split. The eye is at eye height: the target stands on
    // the floor.
    const glm::vec3 highEntry(stand.bodyMins.x, 0.0f, stand.legSplitZ + 1.0f);
    const float drop = eyeHeight(false) - highEntry.z;
    const glm::vec3 eyeAbove = highEntry + glm::vec3(-2.0f * drop, 0.0f, drop);

    return {
        levelRow("head first", false, 0.0f, head.z, HitZone::Head),
        {"head first from below", false, eyeBelow, head, HitZone::Head},
        levelRow("beside the head", false, stand.headMaxs.y + 4.0f, head.z, HitZone::Body),
        levelRow("1 unit under the leg split", false, 0.0f, stand.legSplitZ - 1.0f, HitZone::Legs),
        levelRow("1 unit over the leg split", false, 0.0f, stand.legSplitZ + 1.0f, HitZone::Body),
        {"the entry decides", false, eyeAbove, highEntry, HitZone::Body},
        levelRow("crouched: over the head", true, 0.0f, head.z, HitZone::None),
        levelRow("crouched: head", true, 0.0f, lowHead.z, HitZone::Head),
        levelRow("crouched: 1 unit under the split", true, 0.0f, crouch.legSplitZ - 1.0f,
                 HitZone::Legs),
        levelRow("crouched: 1 unit over the split", true, 0.0f, crouch.legSplitZ + 1.0f,
                 HitZone::Body),
    };
}

bool sameTrace(const Trace &a, const Trace &b) {
    return a.fraction == b.fraction && a.end == b.end && a.normal == b.normal &&
           a.brush == b.brush && a.startSolid == b.startSolid;
}

} // namespace

// Criterion A2 (PLAN 5 and PLAN 8 Hit zones): the head box comes before the body box, the point
// where the ray enters the body box decides between Legs and Body, and crouch lowers the volumes.
// Each row runs on `traceShot` and as one fired shot with the same ray.
TEST_CASE("zones: the head box comes first and the entry point decides the legs") {
    const MapData map = arena();
    for (const ZoneRow &row : zoneRows()) {
        CAPTURE(row.name);
        const bool isHit = row.zone != HitZone::None;
        World world;
        startPlaying(world, map, neutralMatchConfig());
        placeOnGround(world, kShooter, kShooterSpot);
        const glm::vec3 eye = eyeOf(world, kShooter);
        const glm::vec3 origin = eye - row.eye;
        REQUIRE(origin.z >= kShooterSpot.z); // on the floor or above it
        place(world, kTarget, origin, false, row.crouched);
        const PlayerState target = playerOf(world, kTarget);
        const UserCmd cmd = fireAt(eye, origin + row.aim);
        const glm::vec3 direction = viewForward(cmd.yaw, cmd.pitch);

        // The ray enters the box that the row names: the head box, the body box, or neither.
        const std::optional<glm::vec3> entry = entryPoint(eye, direction, target, row.zone);
        REQUIRE(entry.has_value() == isHit);

        const ShotTrace shot =
            traceShot(map, world.state(), kShooter, eye, eye + direction * kShotRange);
        CHECK(shot.zone == row.zone);
        CHECK(int{shot.player} == (isHit ? kTarget : int{kNone}));
        if (isHit) {
            const std::string end = vec(shot.trace.end) + ", expected " + vec(*entry);
            CAPTURE(end);
            CHECK(isNearPoint(shot.trace.end, *entry));
            CHECK(shot.trace.brush == -1);
        }

        advance(world, kShooter, cmd);
        const std::vector<GameEvent> damage = eventsOf(world, EventType::Damage);
        const GameEvent impact = theEvent(world, EventType::Impact);
        CHECK(int{impact.other} == (isHit ? kTarget : int{kNone}));
        REQUIRE(damage.size() == (isHit ? 1U : 0U));
        if (isHit) {
            CHECK(damage.front().zone == row.zone);
            CHECK(int{damage.front().player} == kTarget);
        }
    }
}

// Criterion A2 "Also" (PLAN 5): the relations between the volumes that the Interface of plan.md
// gives. The sizes of the head box and the height of the leg split are [tune] values.
TEST_CASE("zones: hitVolumes holds the body box and the head box inside its top") {
    const HitVolumes stand = hitVolumes(false);
    const HitVolumes crouch = hitVolumes(true);
    const float lowered = kPlayerMaxs.z - kPlayerCrouchMaxZ;

    struct Row {
        std::string name;
        HitVolumes volumes;
        bool crouched;
    };
    for (const Row &row : {Row{"standing", stand, false}, Row{"crouched", crouch, true}}) {
        CAPTURE(row.name);
        const HitVolumes &v = row.volumes;
        CHECK(v.bodyMins == kPlayerMins);
        CHECK(v.bodyMaxs == playerMaxs(row.crouched));
        CHECK(glm::all(glm::lessThan(v.headMins, v.headMaxs)));
        CHECK(v.headMins.x >= v.bodyMins.x);
        CHECK(v.headMins.y >= v.bodyMins.y);
        CHECK(v.headMins.z > v.bodyMins.z);
        CHECK(v.headMaxs.x <= v.bodyMaxs.x);
        CHECK(v.headMaxs.y <= v.bodyMaxs.y);
        CHECK(v.headMaxs.z == v.bodyMaxs.z);
        CHECK(v.legSplitZ > v.bodyMins.z);
        CHECK(v.legSplitZ < v.headMins.z);
    }

    CHECK(crouch.headMins == stand.headMins - glm::vec3(0.0f, 0.0f, lowered));
    CHECK(crouch.headMaxs == stand.headMaxs - glm::vec3(0.0f, 0.0f, lowered));
    CHECK(crouch.legSplitZ == stand.legSplitZ - lowered);
}

// Criterion R3 (PLAN 8 Kinds and Hit zones): a trace hits the first enemy or the map, and nothing
// else. Every row shoots from the eye of slot 0 at (-128, 0, 24). The wall of the map stands at
// X 0.
TEST_CASE("zones: a trace hits the first enemy or the map") {
    const glm::vec3 east(1.0f, 0.0f, 0.0f);
    const glm::vec3 down(0.0f, 0.0f, -1.0f);
    const glm::vec3 eye = kShooterSpot + glm::vec3(0.0f, 0.0f, eyeHeight(false));
    const glm::vec3 atWall(kWallX, 0.0f, eye.z);
    const glm::vec3 far5(512.0f, 0.0f, 24.0f); // the spawn points: behind the wall, off the line
    const glm::vec3 far6(512.0f, 64.0f, 24.0f);

    struct Row {
        std::string name;
        glm::vec3 enemy5, enemy6; // the origins of slot 5 and slot 6
        bool isActive5;
        glm::vec3 direction;
        float length;
        int player;       // the slot that is hit, or kNone
        glm::vec3 mapEnd; // for kNone: where the trace ends
    };
    const std::vector<Row> rows = {
        // The higher slot stands nearer, so the slot order does not give the answer.
        {"two enemies on the line: the nearer one",
         {-24.0f, 0.0f, 24.0f},
         {-64.0f, 0.0f, 24.0f},
         true,
         east,
         kShotRange,
         kSecondEnemy,
         {}},
        {"an enemy behind a wall brush",
         {64.0f, 0.0f, 24.0f},
         far6,
         true,
         east,
         kShotRange,
         kNone,
         atWall},
        {"a wall behind the enemy",
         {-48.0f, 0.0f, 24.0f},
         far6,
         true,
         east,
         kShotRange,
         kTarget,
         {}},
        {"the shooter looks straight down",
         far5,
         far6,
         true,
         down,
         kShotRange,
         kNone,
         {kShooterSpot.x, 0.0f, 0.0f}},
        {"an inactive slot on the line",
         {-48.0f, 0.0f, 24.0f},
         far6,
         false,
         east,
         kShotRange,
         kNone,
         atWall},
        {"the end in open air", far5, far6, true, east, 32.0f, kNone, eye + east * 32.0f},
    };

    const MapData map = wallMap();
    MatchConfig config = neutralMatchConfig();
    config.teamSize = 2;
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World world;
        loadWorld(world, map, config);
        placeOnGround(world, kShooter, kShooterSpot);
        placeOnGround(world, kTarget, row.enemy5);
        placeOnGround(world, kSecondEnemy, row.enemy6);
        editPlayer(world, kTarget, [&row](PlayerState &player) { player.active = row.isActive5; });
        REQUIRE(eyeOf(world, kShooter) == eye);

        const glm::vec3 to = eye + row.direction * row.length;
        const ShotTrace shot = traceShot(map, world.state(), kShooter, eye, to);
        CHECK(int{shot.player} == row.player);
        const std::string end = vec(shot.trace.end);
        CAPTURE(end);

        if (row.player == kNone) {
            // No player hit: the trace is the result of traceBox with a box of size zero.
            const Trace mapTrace = traceBox(map, eye, to, glm::vec3(0.0f), glm::vec3(0.0f));
            REQUIRE(isNearPoint(mapTrace.end, row.mapEnd));
            CHECK(shot.zone == HitZone::None);
            CHECK(sameTrace(shot.trace, mapTrace));
            if (row.length < kShotRange) {
                CHECK(shot.trace.fraction == 1.0f);
                CHECK(shot.trace.end == to);
            } else {
                CHECK(shot.trace.brush >= 0);
            }
        } else {
            // The level ray at eye height enters the head box of the enemy.
            const std::optional<glm::vec3> entry =
                entryPoint(eye, row.direction, playerOf(world, row.player), HitZone::Head);
            REQUIRE(entry.has_value());
            CHECK(shot.zone == HitZone::Head);
            CHECK(isNearPoint(shot.trace.end, *entry));
            CHECK(shot.trace.brush == -1);
            CHECK(isNear(shot.trace.fraction, glm::distance(eye, *entry) / row.length, 0.001f));
        }
    }
}
