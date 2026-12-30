#include "roster.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace roster;
using namespace skills;

// The timed effects that change the movement of the user: the tether and the speed factor.

namespace {

// One tick of a tether in the air from the state `before`: the velocity that the move starts with
// is the direction to the point times `amount`, and gravity takes its part.
glm::vec3 pulledVelocity(const World &world, const PlayerState &before) {
    const glm::vec3 way = before.tetherPoint - before.origin;
    return glm::normalize(way) * tether().row().amount - kUpward * gravityStep(world);
}

// Slot 0 runs with a tether to `point` that has `ticks` left.
void setTether(World &world, glm::vec3 point, std::int32_t ticks) {
    shots::editPlayer(world, kUser, [point, ticks](PlayerState &player) {
        player.tetherEffect = effectOf(tether(), ticks);
        player.tetherPoint = point;
    });
}

// The brushes that the box of slot 0 is partly inside.
int brushesInside(const World &world) {
    const PlayerState &player = playerOf(world, kUser);
    int count = 0;
    for (const Brush &brush : world.map().brushes) {
        count += boxOverlapsBrush(brush, player.origin, kPlayerMins, playerMaxs(player.crouched))
                     ? 1
                     : 0;
    }
    return count;
}

// The speed that slot 0 gets from rest in one tick of full forward on the floor or in the air.
float firstGain(World world, bool isOnGround) {
    const glm::vec3 spot{-600.0f, 0.0f, isOnGround ? 24.0f : 200.0f};
    place(world, kUser, spot, isOnGround);
    advance(world, kUser, forwardCmd());
    return flatSpeed(world, kUser);
}

} // namespace

// Criterion R6, and the worry "a tether never ends". The way from the east half to the point on the
// wall is short enough for the duration, and it leads through the air.
TEST_CASE("tether: every move starts with direction times amount until the user is near the "
          "point") {
    SkillWorld round(tether());
    World &world = round.world;
    sendAwayAllBut(world, {kUser});
    placeInAir(world, kUser, {400.0f, 0.0f, 200.0f});
    const UserCmd cmd = viewCmd(20.0f, 10.0f);
    const glm::vec3 point = aimedPoint(world, tether(), cmd);
    PlayerState before = playerOf(world, kUser);
    before.tetherPoint = point;
    useSkill(world, tether(), cmd);
    CHECK(isNearVector(playerOf(world, kUser).tetherPoint, point));
    CHECK(isNearVector(playerOf(world, kUser).velocity, pulledVelocity(world, before)));
    CHECK(running(playerOf(world, kUser).tetherEffect) ==
          Running{tether().row().durationTicks, tether().id()});

    BrokenTicks wrong;
    int arrival = 0;
    for (int n = 1; arrival == 0 && n < tether().row().durationTicks; ++n) {
        before = playerOf(world, kUser);
        advance(world);
        const PlayerState &player = playerOf(world, kUser);
        const bool isThere = glm::distance(before.origin, point) <= kTetherArriveDistance;
        const glm::vec3 expected = isThere ? before.velocity - kUpward * gravityStep(world)
                                           : pulledVelocity(world, before);
        wrong.add(n, !isNearVector(player.velocity, expected) ||
                         (player.tetherEffect.ticksLeft > 0) == isThere);
        arrival = isThere ? n : 0;
    }
    CAPTURE(wrong.firstTick);
    CHECK(wrong.count == 0);
    CHECK(arrival > 0);
    CHECK(running(playerOf(world, kUser).tetherEffect) == kNotRunning);
    CHECK(glm::length(playerOf(world, kUser).velocity) > tether().row().amount * 0.9f);
}

// Criterion R6: the distance of the arrival, from both sides.
TEST_CASE("tether: it ends at the arrive distance and pulls just outside of it") {
    for (const float beyond : {-0.5f, 0.5f}) {
        CAPTURE(beyond);
        SkillWorld round(tether());
        World &world = round.world;
        sendAwayAllBut(world, {kUser});
        const glm::vec3 spot{0.0f, 0.0f, 200.0f};
        placeInAir(world, kUser, spot);
        setTether(world, spot + glm::vec3(kTetherArriveDistance + beyond, 0.0f, 0.0f), 50);
        advance(world);
        const bool isPulled = beyond > 0.0f;
        CHECK((playerOf(world, kUser).tetherEffect.ticksLeft > 0) == isPulled);
        CHECK(isNear(playerOf(world, kUser).velocity.x, isPulled ? tether().row().amount : 0.0f,
                     0.05f));
    }
}

// Criterion R6: the tether comes before step 1 of PLAN 6, so on the floor the friction of step 4
// takes its part of the new velocity.
TEST_CASE("tether: on the floor the friction acts on the velocity that it sets") {
    SkillWorld round(tether());
    World &world = round.world;
    sendAwayAllBut(world, {kUser});
    placeOnGround(world, kUser, {-400.0f, 0.0f, 24.0f});
    setTether(world, {400.0f, 0.0f, 24.0f}, 50);
    const MoveTuning &move = world.config().move;
    const float amount = tether().row().amount;
    REQUIRE(amount > move.stopSpeed);
    const float expected = amount * (1.0f - move.friction * kTickSeconds);
    for (int n = 1; n <= 3; ++n) { // the same in every tick: nothing adds up
        CAPTURE(n);
        advance(world);
        CHECK(playerOf(world, kUser).grounded);
        CHECK(isNearVector(playerOf(world, kUser).velocity, {expected, 0.0f, 0.0f}));
    }
}

// Criterion R6, and the worry "a tether never ends". The point is behind a wall. The user comes
// free before the last move of the effect, or one tick later, when the effect is over.
TEST_CASE("tether: behind an obstacle it ends after its duration (both sides of the last move)") {
    const int duration = tether().row().durationTicks;
    for (const bool isFreeInTime : {true, false}) {
        CAPTURE(isFreeInTime);
        SkillWorld round(skillConfig(tether().character), wallArena());
        World &world = round.world;
        sendAwayAllBut(world, {kUser});
        useSkill(world, tether(), viewCmd(0.0f, 0.0f)); // move 1 of `duration`
        shots::editPlayer(world, kUser, [](PlayerState &player) {
            player.tetherPoint = glm::vec3(400.0f, 0.0f, 50.0f);
        });
        const int blocked = isFreeInTime ? duration - 1 : duration;
        rounds::idle(world, blocked - 1);
        CHECK(playerOf(world, kUser).tetherEffect.ticksLeft > 0);
        CHECK(isNear(playerOf(world, kUser).origin.x, kPlayerMins.x, 0.1f)); // at the wall
        const float x = 60.0f;                                               // behind it
        placeOnGround(world, kUser, {x, 0.0f, 24.0f});
        advance(world);
        CHECK((playerOf(world, kUser).origin.x > x + 1.0f) == isFreeInTime);
        advance(world);
        CHECK(running(playerOf(world, kUser).tetherEffect) == kNotRunning);
    }
}

// Criterion R6: the velocity is set and not added to, so a push has one move.
TEST_CASE("tether: a push during it lasts until the next move") {
    SkillWorld round(tether());
    World &world = round.world;
    sendAwayAllBut(world, {kUser});
    placeInAir(world, kUser, {-400.0f, 0.0f, 200.0f});
    setTether(world, {400.0f, 0.0f, 200.0f}, 50);
    advance(world);
    shots::editPlayer(world, kUser, [](PlayerState &player) {
        player.velocity += glm::vec3(0.0f, 500.0f, 0.0f);
    });
    const PlayerState before = playerOf(world, kUser);
    advance(world);
    CHECK(isNearVector(playerOf(world, kUser).velocity, pulledVelocity(world, before)));
}

// Criterion R6, and the worry "a tether puts a player into a wall". The views go to walls, to the
// floor, to the ceiling and through other players.
TEST_CASE("tether: it never puts the user into a brush or into a player (table: 60 views)") {
    const std::string walls =
        movement::box({200.0f, -300.0f, 0.0f}, {216.0f, 300.0f, 200.0f}, "wall") +
        movement::box({-300.0f, 150.0f, 0.0f}, {100.0f, 166.0f, 60.0f}, "wall") +
        movement::box({-300.0f, -166.0f, 90.0f}, {100.0f, -150.0f, 300.0f}, "wall");
    SkillWorld round(skillConfig(tether().character), arena(walls));
    const World start = round.world;
    int arrivals = 0;
    int journeys = 0;
    int views = 0;
    for (int turn = 0; turn < 12; ++turn) {
        for (const float pitch : {-60.0f, -20.0f, 0.0f, 20.0f, 60.0f}) {
            const float yaw = -180.0f + 30.0f * static_cast<float>(turn);
            CAPTURE(yaw);
            CAPTURE(pitch);
            World world = start;
            const UserCmd cmd = viewCmd(yaw, pitch);
            useSkill(world, tether(), cmd);
            BrokenTicks inside;
            const int duration = tether().row().durationTicks;
            int n = 1;
            for (; playerOf(world, kUser).tetherEffect.ticksLeft > 0 && n <= duration; ++n) {
                inside.add(n, brushesInside(world) > 0 || overlapCount(world) > 0);
                advance(world);
            }
            CAPTURE(inside.firstTick);
            CHECK(inside.count == 0);
            CHECK(running(playerOf(world, kUser).tetherEffect) == kNotRunning);
            arrivals += n < duration ? 1 : 0;
            const glm::vec3 begin = playerOf(start, kUser).origin;
            journeys += glm::distance(playerOf(world, kUser).origin, begin) > 60.0f ? 1 : 0;
            ++views;
        }
    }
    CHECK(views == 60);
    CHECK(arrivals > views / 2); // most views end near their point
    CHECK(journeys > views / 2);
}

// Criterion R7: `maxSpeed` is the one value that the effect changes.
TEST_CASE("speed factor: walking and running and crouching and the air follow it (table)") {
    struct Row {
        std::string name;
        std::uint16_t buttons;
        float share; // of `maxSpeed`
        bool makesFootsteps;
    };
    const MoveTuning move;
    const std::vector<Row> rows = {
        {"running", 0, 1.0f, true},
        {"walking", kButtonWalk, move.walkSpeedFactor, false},
        {"crouched", kButtonCrouch, move.crouchSpeedFactor, false},
    };
    const float amount = sprint().row().amount;
    REQUIRE(amount > 1.0f);
    for (const Row &row : rows) {
        CAPTURE(row.name);
        for (const bool isSlowed : {false, true}) {
            CAPTURE(isSlowed);
            if (isSlowed && row.share == move.crouchSpeedFactor) {
                continue; // the friction holds a player that is this slow (decision 501)
            }
            SkillWorld round(sprint());
            World &world = round.world;
            sendAwayAllBut(world, {kUser});
            placeOnGround(world, kUser, {-900.0f, 0.0f, 24.0f});
            useSkill(world, sprint(), forwardCmd(0.0f, row.buttons));
            int footsteps = 0;
            for (int n = 1; n <= 200; ++n) {
                if (isSlowed) { // the slow of an enemy, all the way
                    setAreas(world, {skills::areaOf(playerOf(world, kUser).origin, kEnemy, 100)});
                }
                advance(world, kUser, forwardCmd(0.0f, row.buttons));
                footsteps += eventCount(world, EventType::Footstep, kUser);
            }
            const float slow = isSlowed ? slowField().row().amount : 1.0f;
            const float speed = flatSpeed(world, kUser);
            CAPTURE(speed);
            CHECK(isNear(speed, move.maxSpeed * amount * row.share * slow, 0.5f));
            if (!isSlowed) {
                CHECK((footsteps > 0) == row.makesFootsteps);
            }
            CHECK(world.config().move.maxSpeed == move.maxSpeed);
        }
    }
}

// Criterion R7: the exact number of moves, on the floor and in the air.
TEST_CASE("speed factor: it acts on exactly its duration of moves (floor and air)") {
    SkillWorld round(sprint());
    World &world = round.world;
    sendAwayAllBut(world, {kUser});
    const World plain = world;
    useSkill(world, sprint()); // move 1 of the duration
    const int duration = sprint().row().durationTicks;
    rounds::idle(world, duration - 2);
    for (const bool isOnGround : {true, false}) {
        CAPTURE(isOnGround);
        const float normal = firstGain(plain, isOnGround);
        REQUIRE(normal > 1.0f);
        CHECK(isNear(firstGain(world, isOnGround), normal * sprint().row().amount, 0.01f));
        World over = world;
        advance(over);
        CHECK(isNear(firstGain(over, isOnGround), normal, 0.01f));
    }
}
