#include "skills.h"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace p341;
using namespace players;
using namespace skills;

// Dash is `View` and `Impulse`. Float is `Self` and `GravityFactor`. "Tick T" is the tick of a use.

namespace {

// High above the floor, away from the staged players.
constexpr glm::vec3 kHigh{-128.0f, -300.0f, 250.0f};

bool sameTuning(const MoveTuning &a, const MoveTuning &b) {
    return a.gravity == b.gravity && a.maxSpeed == b.maxSpeed &&
           a.crouchSpeedFactor == b.crouchSpeedFactor && a.walkSpeedFactor == b.walkSpeedFactor &&
           a.groundAccel == b.groundAccel && a.airAccel == b.airAccel && a.friction == b.friction &&
           a.stopSpeed == b.stopSpeed && a.jumpVelocity == b.jumpVelocity &&
           a.stepHeight == b.stepHeight && a.minWalkNormalZ == b.minWalkNormalZ &&
           a.overclip == b.overclip && a.airControl == b.airControl && a.autoHop == b.autoHop;
}

} // namespace

// Criteria A2a and A1g, and the worries "Dash ignores the pitch", "Dash replaces the velocity and
// does not add" and "the effect comes one tick after the press". A second world gets the same
// command with no button, so gravity is in both.
TEST_CASE("dash: the velocity and the move of tick T gain the view direction times the amount "
          "(table: 5 views and 2 velocities)") {
    const float amount = dash().row().amount;
    for (const ViewAngles view :
         {ViewAngles{0.0f, 0.0f}, ViewAngles{90.0f, 0.0f}, ViewAngles{-135.0f, 45.0f},
          ViewAngles{30.0f, -60.0f}, ViewAngles{10.0f, 89.0f}}) {
        CAPTURE(view.yaw);
        CAPTURE(view.pitch);
        for (const glm::vec3 velocity : {glm::vec3(0.0f), glm::vec3(150.0f, -80.0f, 60.0f)}) {
            CAPTURE(velocity.x);
            SkillWorld round(dash());
            World &world = round.world;
            placeInAir(world, kUser, kHigh);
            shots::editPlayer(world, kUser,
                              [velocity](PlayerState &player) { player.velocity = velocity; });
            World idle = world;
            advance(idle, kUser, viewCmd(view.yaw, view.pitch));
            useSkill(world, dash(), viewCmd(view.yaw, view.pitch));

            const PlayerState &with = playerOf(world, kUser);
            const PlayerState &without = playerOf(idle, kUser);
            const glm::vec3 gain = viewForward(view.yaw, view.pitch) * amount;
            INFO("velocity ", text(with), ", without Dash ", text(without));
            CHECK(glm::distance(with.velocity - without.velocity, gain) <= kSpeedTolerance);
            CHECK(glm::distance(with.origin - without.origin, gain * kTickSeconds) <= 0.01f);
        }
    }
}

// Criterion A1i, and the worries "Float changes the gravity of every player" and "Float changes the
// config". Every other player falls or flies beside the user.
TEST_CASE(
    "movement skills: the config and the movement of every other player stay (table: Dash and "
    "Float)") {
    for (const Skill &skill : {dash(), floatSkill()}) {
        CAPTURE(skill.name);
        SkillWorld round(skill);
        World &world = round.world;
        stage(world, 250.0f);
        const MoveTuning before = world.config().move;
        World idle = world;
        BrokenTicks changed;
        for (int n = 0; n <= 60; ++n) { // tick T + n
            if (n == 0) {
                useSkill(world, skill, viewCmd(kAwayYaw, 0.0f));
            } else {
                advance(world);
            }
            advance(idle);
            for (const int slot : kActiveSlots) {
                changed.add(n, slot != kUser &&
                                   !hasSameMotion(playerOf(world, slot), playerOf(idle, slot)));
            }
        }
        CHECK_FALSE(hasSameMotion(playerOf(world, kUser), playerOf(idle, kUser)));
        CAPTURE(changed.firstTick);
        CHECK(changed.count == 0);
        CHECK(sameTuning(world.config().move, before));
    }
}

// Criterion A2d, and the worries "Float works for one tick less" and "the effect comes one tick
// after the press". The player goes back to its height before each tick, because a whole Float is a
// longer fall than the room. The velocity goes on.
TEST_CASE("float: the gravity has the factor for exactly durationTicks ticks from tick T on") {
    const SkillRow row = floatSkill().row();
    REQUIRE(std::abs(row.amount - 1.0f) > 0.1f);
    SkillWorld round(floatSkill());
    World &world = round.world;
    placeInAir(world, kUser, kHigh);
    BrokenTicks wrongFall;
    BrokenTicks wrongTimer;
    for (int n = 0; n <= row.durationTicks + 3; ++n) { // tick T + n
        const float before = playerOf(world, kUser).velocity.z;
        if (n == 0) {
            useSkill(world, floatSkill());
        } else {
            advance(world);
        }
        const float factor = n < row.durationTicks ? row.amount : 1.0f;
        const float fall = before - playerOf(world, kUser).velocity.z;
        wrongFall.add(n, !isNear(fall, gravityStep(world) * factor, kSpeedTolerance));
        const Running expected =
            n < row.durationTicks ? Running{row.durationTicks - n, floatSkill().id()} : kNotRunning;
        wrongTimer.add(n, running(playerOf(world, kUser).gravityEffect) != expected);
        shots::editPlayer(world, kUser, [](PlayerState &player) { player.origin = kHigh; });
    }
    CAPTURE(wrongFall.firstTick);
    CHECK(wrongFall.count == 0);
    CAPTURE(wrongTimer.firstTick);
    CHECK(wrongTimer.count == 0);
}

// Criterion A2d: the height is that of PLAN 6 with the gravity of the player.
TEST_CASE("float: a jump rises by jumpVelocity squared / (2 x gravity x amount)") {
    SkillWorld round(floatSkill());
    World &world = round.world;
    useSkill(world, floatSkill());
    const float start = playerOf(world, kUser).origin.z;
    advance(world, kUser, buttonCmd(kButtonJump));
    float top = start;
    while (playerOf(world, kUser).velocity.z > 0.0f) {
        advance(world);
        top = std::max(top, playerOf(world, kUser).origin.z);
        REQUIRE(playerOf(world, kUser).gravityEffect.ticksLeft > 0);
    }
    const MoveTuning &move = world.config().move;
    const float height =
        move.jumpVelocity * move.jumpVelocity / (2.0f * move.gravity * floatSkill().row().amount);
    CAPTURE(top - start);
    CHECK(isNear(top - start, height, 0.01f * height));
}

// Criterion R11 (decision 210), and the worry "Float makes the jump pad throw too high".
TEST_CASE("float: the target of a jump pad stays the top of the arc") {
    const glm::vec3 target(200.0f, 0.0f, 260.0f);
    const MapData map = movement::roomMap(
        "", movement::jumpPad({-32.0f, -32.0f, 0.0f}, {32.0f, 32.0f, 64.0f}, target));
    MatchConfig config = skillConfig(mast());
    config.teamSize = 1; // the map has one spawn point per side
    World world;
    shots::startPlaying(world, map, config);
    placeOnGround(world, kUser, {-200.0f, 0.0f, 24.0f});
    useSkill(world, floatSkill());
    placeOnGround(world, kUser, {0.0f, 0.0f, 24.0f}); // in the pad
    advance(world);
    REQUIRE(eventCount(world, EventType::JumpPad, kUser) == 1);
    glm::vec3 top = playerOf(world, kUser).origin;
    while (playerOf(world, kUser).velocity.z > 0.0f) {
        advance(world);
        const glm::vec3 origin = playerOf(world, kUser).origin;
        top = origin.z > top.z ? origin : top;
        REQUIRE(playerOf(world, kUser).gravityEffect.ticksLeft > 0);
    }
    INFO("top of the arc ", movement::vec(top));
    CHECK(isNear(top.z, target.z, 1.0f));
    CHECK(glm::length(glm::vec2(top - target)) <= 4.0f);
}
