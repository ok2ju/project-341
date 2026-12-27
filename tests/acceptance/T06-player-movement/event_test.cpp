#include <doctest/doctest.h>

#include "movement.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

using namespace p341;
using namespace movement;

// Criterion A5 and decision 126. Each run lasts 400 ticks. The footstep distance and the walk
// speed are [tune]: they come from kFootstepDistance and from the MatchConfig.
TEST_CASE("footstep: one per footstep distance above the walk speed and none with walk or crouch") {
    const MapData map = flatMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());
    const float runSpeed = world.config().move.maxSpeed; // 320
    // Under the walk speed. It is 0.4 with the PLAN value of the walk speed factor.
    const float slowForward = 0.8f * world.config().move.walkSpeedFactor;
    const glm::vec3 start(-900.0f, 0.0f, 24.0f);

    struct Row {
        const char *name;
        float startSpeed;
        float forward;
        std::uint16_t buttons;
        bool hasFootsteps;
    };
    const std::vector<Row> rows = {
        {"run", runSpeed, 1.0f, 0, true},
        {"run then walk", runSpeed, 1.0f, kButtonWalk, false},
        {"run then crouch", runSpeed, 1.0f, kButtonCrouch, false},
        {"walk from rest", 0.0f, 1.0f, kButtonWalk, false},
        {"crouch from rest", 0.0f, 1.0f, kButtonCrouch, false},
        {"slow from rest", 0.0f, slowForward, 0, false},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        placeOnGround(world, start, {row.startSpeed, 0.0f, 0.0f});
        float path = 0.0f; // the summed horizontal path
        int footsteps = 0;
        for (int tick = 1; tick <= 400; ++tick) {
            const glm::vec3 before = playerOf(world).origin;
            advance(world, moveCmd(0.0f, row.forward, 0.0f, row.buttons));
            path += horizontal(playerOf(world).origin - before);
            footsteps += eventCount(world, EventType::Footstep);
        }
        CAPTURE(path);
        if (row.hasFootsteps) {
            // The path ends at least 10 units from a multiple of the footstep distance, so
            // rounding does not decide the count.
            const float rest = std::fmod(path, kFootstepDistance);
            REQUIRE(rest >= 10.0f);
            REQUIRE(rest <= kFootstepDistance - 10.0f);
            CHECK(footsteps == static_cast<int>(std::floor(path / kFootstepDistance)));
        } else {
            CHECK(footsteps == 0);
        }
    }

    SUBCASE("no footstep in the air") {
        placeInAir(world, {-900.0f, 0.0f, 300.0f}, {runSpeed, 0.0f, 0.0f});
        int footstepsBeforeLanding = 0;
        int landTick = 0;
        for (int tick = 1; tick <= 400 && landTick == 0; ++tick) {
            advance(world, idleCmd());
            if (eventCount(world, EventType::Land) > 0) {
                landTick = tick;
            } else {
                footstepsBeforeLanding += eventCount(world, EventType::Footstep);
            }
        }
        REQUIRE(landTick > 0);
        CHECK(footstepsBeforeLanding == 0);
    }
}

// Criterion A7. Each event carries its number in `amount`.
TEST_CASE("event: events above kMaxEvents are dropped and counted") {
    const int extra = 44;
    EventList list;
    for (int i = 0; i < kMaxEvents + extra; ++i) {
        GameEvent event;
        event.type = EventType::Footstep;
        event.player = 0;
        event.amount = static_cast<float>(i);
        list.push(event);
    }
    REQUIRE(list.events().size() == static_cast<std::size_t>(kMaxEvents));
    int outOfOrder = 0;
    for (std::size_t i = 0; i < list.events().size(); ++i) {
        if (list.events()[i].amount != static_cast<float>(i)) {
            ++outOfOrder;
        }
    }
    CHECK(outOfOrder == 0); // the first kMaxEvents events, in order
    CHECK(list.dropped() == extra);

    list.clear();
    CHECK(list.events().empty());
    CHECK(list.dropped() == 0);
}

// Criterion R11 and decision 157. `pos` is the origin before the tick for Jump and after the tick
// for Land. The other fields keep their empty values.
TEST_CASE("event: a jump emits one Jump and one Land with the player and the position") {
    const MapData map = flatMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());
    advance(world, idleCmd()); // the first tick of the round, which emits MatchPhase
    placeOnGround(world, kStart);

    const auto checkFields = [](const GameEvent &event, EventType type, glm::vec3 pos) {
        CHECK(event.type == type);
        CHECK(event.player == 0);
        INFO("pos ", vec(event.pos), ", expected ", vec(pos));
        CHECK(glm::distance(event.pos, pos) <= kPositionTolerance);
        CHECK(event.other == kNone);
        CHECK(event.param == 0);
        CHECK(event.zone == HitZone::None);
        CHECK(event.amount == 0.0f);
        CHECK(event.pos2 == glm::vec3(0.0f));
    };

    advance(world, buttonCmd(kButtonJump));
    REQUIRE(world.events().size() == 1U);
    checkFields(world.events()[0], EventType::Jump, kStart);

    // The next tick emits nothing, and the Jump of the tick before is gone.
    advance(world, idleCmd());
    CHECK(world.events().empty());

    int jumps = 1;
    int lands = 0;
    for (int tick = 3; tick <= 170 && lands == 0; ++tick) {
        advance(world, idleCmd());
        jumps += eventCount(world, EventType::Jump);
        if (eventCount(world, EventType::Land) > 0) {
            REQUIRE(world.events().size() == 1U);
            checkFields(world.events()[0], EventType::Land, playerOf(world).origin);
            ++lands;
        }
    }
    CHECK(jumps == 1);
    CHECK(lands == 1);
}
