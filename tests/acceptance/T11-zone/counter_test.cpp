#include <doctest/doctest.h>

#include "zone.h"

#include <glm/glm.hpp>

#include <string>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace rounds;
using namespace zone;

// Criterion A1 and the worries "a counter gains on the unlock tick" and "a counter gains while a
// living enemy is in the zone". The two control rows prove that the same setup gains when the rule
// allows it. `T` is `roundTimer` after the tick.
TEST_CASE(
    "counter: it does not run before the unlock or with an enemy or with nobody in the zone") {
    struct Row {
        std::string name;
        bool isSlot0In;
        bool isSlot5In;
        int firstTick; // `T` of the first checked tick
        int lastTick;  // `T` of the last checked tick
        int holder;    // the team that gains 1 on each checked tick, or kNobody
    };
    const int firstGain = kUnlock + 1;
    const int lastGain = kUnlock + 3;
    const std::vector<Row> rows = {
        {"before the unlock", true, false, 1, kUnlock, kNobody},
        {"an enemy in the zone", true, true, firstGain, lastGain, kNobody},
        {"nobody in the zone", false, false, firstGain, lastGain, kNobody},
        {"control: team A alone", true, false, firstGain, lastGain, kTeamA},
        {"control: team B alone", false, true, firstGain, lastGain, kTeamB},
    };
    const MapData map = zoneMap(1);
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World world;
        loadWorld(world, map, zoneConfig());
        if (row.isSlot0In) {
            putIn(world, kMover);
        }
        if (row.isSlot5In) {
            putIn(world, kEnemy);
        }

        for (int timer = 1; timer <= row.lastTick; ++timer) {
            idle(world, 1);
            REQUIRE(world.state().phase == MatchPhase::Playing);
            REQUIRE(world.state().roundTimer == timer);
            if (timer < row.firstTick) {
                continue;
            }
            CAPTURE(timer);
            // The control rows: {1, 0}, {2, 0}, {3, 0} for team A.
            CHECK(world.state().zoneCounter == scoreOf(row.holder, timer - kUnlock));
            CHECK(holderOf(world) == row.holder);
        }
    }
}

// Criterion A2 and the worry "a counter resets when the team leaves". One round, step by step.
TEST_CASE("counter: it keeps its value when the team leaves the zone") {
    struct Step {
        std::string name;
        int slot; // the slot that moves before the ticks of this step
        bool isIn;
        int ticks;
        int holder;  // the team that gains 1 on each tick of this step, or kNobody
        Score after; // `zoneCounter` after the last tick of this step
    };
    const std::vector<Step> steps = {
        {"team A holds", kMover, true, 2, kTeamA, {2, 0}},
        {"slot 0 goes out", kMover, false, 5, kNobody, {2, 0}},
        {"slot 5 goes in", kEnemy, true, 2, kTeamB, {2, 2}},
        {"slot 0 goes in too", kMover, true, 2, kNobody, {2, 2}},
        {"slot 5 goes out", kEnemy, false, 1, kTeamA, {3, 2}},
    };
    const MapData map = zoneMap(1);
    World world;
    loadWorld(world, map, zoneConfig());
    enterUnlockTick(world);

    for (const Step &step : steps) {
        CAPTURE(step.name);
        if (step.isIn) {
            putIn(world, step.slot);
        } else {
            putOut(world, step.slot);
        }
        for (int tick = 1; tick <= step.ticks; ++tick) {
            CAPTURE(tick);
            idle(world, 1);
            CHECK(holderOf(world) == step.holder);
        }
        CHECK(world.state().zoneCounter == step.after);
        REQUIRE(world.state().phase == MatchPhase::Playing);
    }
}

// Criterion R2 (PLAN 7): "in the zone" is an overlap of the player box and the volume. One tick
// after the unlock tick, slot 5 on its spawn point.
TEST_CASE("counter: a player is in the zone when its box overlaps the volume") {
    struct Row {
        std::string name;
        glm::vec3 origin; // of slot 0
        bool isGrounded;
        Score zoneCounter;
        int holder;
    };
    // The origin X of a box whose east face is on the west face of the volume.
    const float touchX = kZoneMins.x - kPlayerMaxs.x;
    const std::vector<Row> rows = {
        {"the box is 1 unit inside the west face",
         {touchX + 1.0f, 0.0f, kFloorOriginZ},
         true,
         {1, 0},
         kTeamA},
        {"the box is 1 unit clear of the west face",
         {touchX - 1.0f, 0.0f, kFloorOriginZ},
         true,
         {0, 0},
         kNobody},
        {"the box is in the air 8 units above the top face",
         {0.0f, 0.0f, kZoneMaxs.z + 8.0f - kPlayerMins.z},
         false,
         {0, 0},
         kNobody},
    };
    const MapData map = zoneMap(1);
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World world;
        loadWorld(world, map, zoneConfig());
        enterUnlockTick(world);
        place(world, kMover, row.origin, row.isGrounded);

        idle(world, 1);
        CAPTURE(text(playerOf(world, kMover)));
        CHECK(world.state().zoneCounter == row.zoneCounter);
        CHECK(holderOf(world) == row.holder);
    }
}

// Criterion R3 (PLAN 8) and the worry "a counter gains from a dead player". teamSize 2, two ticks
// after the unlock tick. Each team keeps a living player, so no row ends the round.
TEST_CASE("counter: only living players hold the zone or block it") {
    const int slot6 = kEnemy + 1;
    struct Row {
        std::string name;
        std::vector<int> in;   // every other slot is on its spawn point
        std::vector<int> dead; // dead before the two ticks
        int holder;
        Score zoneCounter; // after the two ticks
    };
    const std::vector<Row> rows = {
        {"a dead enemy does not block", {kMover, kEnemy}, {kEnemy}, kTeamA, {2, 0}},
        {"a dead player does not hold", {kMover}, {kMover}, kNobody, {0, 0}},
        {"any player of the team holds", {kTeammate}, {}, kTeamA, {2, 0}},
        {"two players give 1 per tick", {kMover, kTeammate}, {}, kTeamA, {2, 0}},
        {"one living enemy blocks", {kMover, kTeammate, slot6}, {}, kNobody, {0, 0}},
    };
    const MapData map = zoneMap(2);
    for (const Row &row : rows) {
        CAPTURE(row.name);
        MatchConfig config = zoneConfig();
        config.teamSize = 2;
        World world;
        loadWorld(world, map, config);
        enterUnlockTick(world);
        for (const int slot : row.in) {
            putIn(world, slot);
        }
        for (const int slot : row.dead) {
            kill(world, slot);
        }

        for (int tick = 1; tick <= 2; ++tick) {
            CAPTURE(tick);
            idle(world, 1);
            CHECK(holderOf(world) == row.holder);
        }
        CHECK(world.state().zoneCounter == row.zoneCounter);
        CHECK(world.state().phase == MatchPhase::Playing);
    }
}
