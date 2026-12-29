#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/perception.h"
#include "map/map.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "senses.h"

#include <glm/glm.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

using namespace p341;
using namespace senses;

namespace {

// "At `hearingRadius(type) - 16`" and "at `hearingRadius(type) + 16`" of A2 in plan.md.
constexpr float kRadiusMargin = 16.0f;

// Where the enemy of A2 makes its sound. The bot stands east of it, on the same Y.
constexpr glm::vec3 kSoundSpot{-448.0f, 0.0f, 24.0f};
// The same for the JumpPad row: the centre of the pad, for a player on the floor.
constexpr glm::vec3 kPadSpot{-448.0f, -512.0f, 24.0f};

// The room with one jump pad around kPadSpot, 64 wide and 64 high. Its target is straight above
// it, so the pad moves a player up and not to a side.
MapData padMap() {
    return movement::roomMap("", movement::jumpPad(kPadSpot + glm::vec3(-32.0f, -32.0f, -24.0f),
                                                   kPadSpot + glm::vec3(32.0f, 32.0f, 40.0f),
                                                   kPadSpot + glm::vec3(0.0f, 0.0f, 276.0f)));
}

// The state of the enemy before the tick of its sound.

void atRest(World &world, glm::vec3 spot) { players::placeOnGround(world, kEnemy, spot); }

// In the air, 2 units above its rest and fast enough to fall 4 units in one tick.
void aboutToLand(World &world, glm::vec3 spot) {
    const float gap = 2.0f;
    players::placeInAir(world, kEnemy, spot + glm::vec3(0.0f, 0.0f, gap));
    shots::editPlayer(world, kEnemy, [gap](PlayerState &player) {
        player.velocity.z = -2.0f * gap / kTickSeconds;
    });
}

// At full speed to the north, 1 unit of ground travel before its next footstep.
void aboutToStep(World &world, glm::vec3 spot) {
    players::placeOnGround(world, kEnemy, spot);
    const float speed = world.config().move.maxSpeed;
    shots::editPlayer(world, kEnemy, [speed](PlayerState &player) {
        player.velocity = glm::vec3(0.0f, speed, 0.0f);
        player.footstepDistance = kFootstepDistance - 1.0f;
    });
}

} // namespace

// Criterion A2, the table. Each row runs twice: with the bot `kRadiusMargin` inside the radius
// and `kRadiusMargin` outside it. The bot looks away from the enemy, so it sees nothing. The radius
// test uses the two origins of the state after the tick (owner answer 4).
TEST_CASE("hearing: each sound is heard inside its radius and not outside") {
    struct Row {
        const char *name;
        EventType type;
        glm::vec3 spot;
        void (*prepare)(World &world, glm::vec3 spot);
        UserCmd cmd; // of the enemy, on the tick of the sound
    };
    const std::vector<Row> rows = {
        {"Jump", EventType::Jump, kSoundSpot, atRest, players::buttonCmd(kButtonJump)},
        {"Land", EventType::Land, kSoundSpot, aboutToLand, UserCmd{}},
        {"Footstep", EventType::Footstep, kSoundSpot, aboutToStep, players::forwardCmd(90.0f)},
        {"JumpPad", EventType::JumpPad, kPadSpot, atRest, UserCmd{}},
        // The shot goes west, away from the bot.
        {"WeaponFire", EventType::WeaponFire, kSoundSpot, atRest, shots::fireAlong(180.0f)},
    };
    const MapData map = padMap();
    for (const Row &row : rows) {
        const float radius = hearingRadius(row.type);
        CAPTURE(row.name);
        CAPTURE(radius);
        REQUIRE(radius > 2.0f * kRadiusMargin);
        for (const bool isInside : {true, false}) {
            CAPTURE(isInside);
            World world;
            shots::startPlaying(world, map, neutralMatchConfig());
            row.prepare(world, row.spot);
            const float wanted = isInside ? radius - kRadiusMargin : radius + kRadiusMargin;
            placeLooking(world, kBot, row.spot + glm::vec3(wanted, 0.0f, 0.0f), 0.0f);

            Mind mind;
            loop(world, holdStillBut(world, kEnemy, row.cmd), mind);

            // The tick gave this sound of the enemy and no other one.
            const std::string events = shots::eventTypes(world);
            CAPTURE(events);
            REQUIRE(hasEvent(world, row.type, kEnemy));
            REQUIRE(soundCount(world, kEnemy) == 1);
            // The bot is on its side of the radius, by half the margin or more, and sees nothing.
            const float distance = distanceBetween(world, kBot, kEnemy);
            CAPTURE(distance);
            REQUIRE(std::abs(distance - wanted) <= kRadiusMargin * 0.5f);
            REQUIRE(viewAngle(world, kBot, kEnemy) > kViewHalfAngle);

            const std::string beliefs = text(mind.bot);
            CAPTURE(beliefs);
            if (isInside) {
                CHECK(hearsNow(world, mind.bot, kEnemy));
                CHECK(mind.bot.beliefs().size() == 1U);
            } else {
                CHECK(mind.bot.beliefs().empty());
            }
        }
    }

    // "Every other type: 0" of the Interface: no other event is a sound.
    for (const EventType type : {EventType::Impact, EventType::Damage, EventType::Death,
                                 EventType::ZoneUnlock, EventType::MatchPhase}) {
        CAPTURE(shots::name(type));
        CHECK(hearingRadius(type) == 0.0f);
    }
}

// Criterion A2, the second part. The enemy moves north behind the bot for 2 s and stays inside
// the footstep radius. The row that runs is the contrast: the same path gives a belief.
TEST_CASE(
    "hearing: an enemy that walks or moves crouched inside the footstep radius is not heard") {
    struct Row {
        const char *name;
        std::uint16_t buttons;
        bool isHeard;
    };
    const std::vector<Row> rows = {
        {"runs", 0, true},
        {"walks", kButtonWalk, false},
        {"moves crouched", kButtonCrouch, false},
    };
    const MapData map = shots::arena();
    const float radius = hearingRadius(EventType::Footstep);
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World world;
        shots::startPlaying(world, map, neutralMatchConfig());
        placeLooking(world, kBot, {0.0f, 0.0f, 24.0f}, 0.0f);
        players::placeOnGround(world, kEnemy, {-96.0f, -320.0f, 24.0f});

        Mind mind;
        float path = 0.0f;
        float farthest = 0.0f;
        float smallestAngle = 180.0f;
        int heardCalls = 0;
        int beliefCalls = 0;
        for (int call = 1; call <= 2 * kTickRate; ++call) {
            const glm::vec3 before = players::playerOf(world, kEnemy).origin;
            loop(world, holdStillBut(world, kEnemy, players::forwardCmd(90.0f, row.buttons)), mind);
            path += glm::distance(before, players::playerOf(world, kEnemy).origin);
            farthest = std::max(farthest, distanceBetween(world, kBot, kEnemy));
            smallestAngle = std::min(smallestAngle, viewAngle(world, kBot, kEnemy));
            heardCalls += hearsNow(world, mind.bot, kEnemy) ? 1 : 0;
            beliefCalls += mind.bot.beliefs().empty() ? 0 : 1;
        }
        CAPTURE(path);
        CAPTURE(farthest);
        CAPTURE(smallestAngle);
        // The enemy moved the distance of a footstep or more, always inside the radius and never
        // in the view of the bot.
        REQUIRE(path >= kFootstepDistance);
        REQUIRE(farthest < radius);
        REQUIRE(smallestAngle > kViewHalfAngle);
        if (row.isHeard) {
            CHECK(heardCalls > 0);
        } else {
            CHECK(beliefCalls == 0);
        }
    }
}

// Criterion A3 (owner answer 4). The real origin is the origin of the enemy in the state, not the
// `pos` of the event, which is its eye.
TEST_CASE("hearing: a heard position is within kHearingError of the real origin") {
    const int soundsWanted = 20;
    const MapData map = shots::arena();
    World world;
    shots::startPlaying(world, map, neutralMatchConfig());
    placeShooterBehind(world);
    REQUIRE(viewAngle(world, kBot, kEnemy) > kViewHalfAngle);
    REQUIRE(distanceBetween(world, kBot, kEnemy) < hearingRadius(EventType::WeaponFire));

    Mind mind;
    std::vector<glm::vec3> offsets; // from the real origin to the heard position
    players::BrokenTicks wrong;
    for (int call = 1; call <= 20 * kTickRate && std::ssize(offsets) < soundsWanted; ++call) {
        loop(world, shooterBehindCmds(world), mind);
        if (!hasEvent(world, EventType::WeaponFire, kEnemy)) {
            continue;
        }
        const std::optional<Belief> belief = beliefAbout(mind.bot, kEnemy);
        REQUIRE(belief.has_value());
        wrong.add(call, !hearsNow(world, mind.bot, kEnemy));
        offsets.push_back(belief->position - players::playerOf(world, kEnemy).origin);
    }
    REQUIRE(std::ssize(offsets) == soundsWanted);
    const std::string beliefs = text(mind.bot);
    CAPTURE(beliefs);
    CAPTURE(wrong.firstTick);
    // Each of the 20: `Heard`, age 0, at the height of the origin, at most kHearingError away.
    CHECK(wrong.count == 0);

    // "The 20 positions are not all equal", so the heard position is not always the origin.
    int different = 0;
    // The offset has a random direction: the 20 offsets point into three or four of the four
    // quarters of the plane. For a direction with an even chance, 20 offsets stay inside two
    // quarters in about 6 of a million seeds.
    std::set<int> quarters;
    for (const glm::vec3 &offset : offsets) {
        different += offset == offsets.front() ? 0 : 1;
        quarters.insert((offset.x >= 0.0f ? 1 : 0) + (offset.y >= 0.0f ? 2 : 0));
    }
    CHECK(different > 0);
    CHECK(quarters.size() >= 3U);
}

// Criterion R3 (PLAN 9). The enemy is in the view of the bot and behind the wall, so only the wall
// stops the sight. The first loops are the contrast: with no sound the bot knows nothing.
TEST_CASE("hearing: a shot of an enemy behind a wall inside the radius is heard") {
    const MapData map = shots::wallMap();
    World world;
    shots::startPlaying(world, map, neutralMatchConfig());
    shots::placeDuel(world);
    look(world, kBot, 0.0f);
    REQUIRE(viewAngle(world, kBot, kEnemy) <= kViewHalfAngle);
    REQUIRE_FALSE(hasClearRay(world, kBot, kEnemy));
    REQUIRE(distanceBetween(world, kBot, kEnemy) < hearingRadius(EventType::WeaponFire));

    Mind mind;
    int beliefCalls = 0;
    for (int call = 1; call <= 10; ++call) {
        loop(world, mind);
        beliefCalls += mind.bot.beliefs().empty() ? 0 : 1;
    }
    CHECK(beliefCalls == 0);

    // The shot goes east, away from the wall and the bot.
    loop(world, holdStillBut(world, kEnemy, shots::fireAlong(0.0f)), mind);
    REQUIRE(hasEvent(world, EventType::WeaponFire, kEnemy));
    const std::string beliefs = text(mind.bot);
    CAPTURE(beliefs);
    CHECK(hearsNow(world, mind.bot, kEnemy));
    CHECK(mind.bot.beliefs().size() == 1U);
}
