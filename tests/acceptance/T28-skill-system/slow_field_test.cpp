#include "skills.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace skills;

// Slow field is `AimPoint` and `SlowArea`. "Tick T" is the tick of a use. Most cases measure one
// tick of a player that starts at rest: its speed after the tick is acceleration x dt x wish speed,
// so it shows the factor on the wish speed.

namespace {

// The centre of a restored area, at the height of the origin of a player on the floor.
constexpr glm::vec3 kCentre{0.0f, 0.0f, 24.0f};
constexpr std::int32_t kLong = 1000; // ticks, longer than a case that restores it

float slowAmount() { return slowField().row().amount; }
float slowRadius() { return slowField().row().radius; }

UserCmd runCmd(std::uint16_t buttons = 0) { return forwardCmd(0.0f, buttons); }

// The speed after one tick from rest with the wish speed `wish`.
float firstSpeed(const World &world, float wish, bool grounded = true) {
    const MoveTuning &move = world.config().move;
    return (grounded ? move.groundAccel : move.airAccel) * kTickSeconds * wish;
}

} // namespace

// Criterion A2b, and the worries "the aim point stops at a player" and "the aim point goes on
// through the wall". The enemy stands in the way of the view in every row.
TEST_CASE("slow field: the centre is where the ray from the eye meets the map or ends (table: 5 "
          "rays)") {
    const float range = slowField().row().range;
    const MapData open = arena();
    const MapData walled = wallArena();
    struct Row {
        std::string name;
        const MapData *map;
        glm::vec3 user;
        bool crouched;
        float yaw;
        float pitch;
        glm::vec3 centre;
    };
    const std::vector<Row> rows = {
        {"in the open at full range",
         &open,
         {-900.0f, 0.0f, 24.0f},
         false,
         0.0f,
         0.0f,
         {-900.0f + range, 0.0f, 50.0f}},
        {"on the floor", &open, {-300.0f, 0.0f, 24.0f}, false, 0.0f, -45.0f, {-250.0f, 0.0f, 0.0f}},
        {"on the wall of the room",
         &open,
         {-600.0f, 0.0f, 24.0f},
         false,
         180.0f,
         0.0f,
         {-1024.0f, 0.0f, 50.0f}},
        {"on a wall in the room",
         &walled,
         {-200.0f, 0.0f, 24.0f},
         false,
         0.0f,
         0.0f,
         {0.0f, 0.0f, 50.0f}},
        {"from a crouched eye",
         &walled,
         {-200.0f, 0.0f, 24.0f},
         true,
         0.0f,
         0.0f,
         {0.0f, 0.0f, 36.0f}},
    };
    REQUIRE(range < 1900.0f); // the room is 2048 long
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World world;
        shots::startPlaying(world, *row.map, skillConfig(bolt()));
        stage(world);
        placeOnGround(world, kUser, row.user, row.crouched);
        const float side = row.yaw == 0.0f ? 1.0f : -1.0f;
        placeOnGround(world, kEnemy, row.user + glm::vec3(side * 60.0f, 0.0f, 0.0f));
        useSkill(world, slowField(),
                 viewCmd(row.yaw, row.pitch, row.crouched ? kButtonCrouch : std::uint16_t{0}));
        REQUIRE(activeAreas(world) == 1);
        const Area &area = world.state().areas[0];
        INFO("centre ", movement::vec(area.origin));
        CHECK(shots::isNearPoint(area.origin, row.centre));
        CHECK(area.ticksLeft == slowField().row().durationTicks);
        CHECK(area.owner == kUser);
        CHECK(area.skill == slowField().id());
    }
}

// Criteria A2b and A4: the area belongs to the slot that used the skill. With slot 0 as the only
// user, a constant owner would pass.
TEST_CASE("slow field: the owner of the area is its user (table: a user of each team)") {
    for (const int user : {kSecondTeammate, kSecondEnemy}) {
        CAPTURE(user);
        SkillWorld round(skillConfig(bolt(), bolt()));
        World &world = round.world;
        useSkill(world, slowField(), {}, user);
        REQUIRE(activeAreas(world) == 1);
        CHECK(int{world.state().areas[0].owner} == user);
        CHECK(cooldownOf(world, slowField(), user) == slowField().row().cooldownTicks);
        CHECK(cooldownOf(world, slowField(), kUser) == 0);
    }
}

// Criterion A2b, and the worry "the area is one tick short or long". The enemy starts each tick at
// rest in the area. It moves after the user, so tick T is the first slow one.
TEST_CASE("slow field: it slows for exactly durationTicks ticks from tick T on") {
    const SkillRow row = slowField().row();
    SkillWorld round(slowField());
    World &world = round.world;
    const float full = firstSpeed(world, world.config().move.maxSpeed);
    REQUIRE(full * (1.0f - row.amount) > 10.0f * kSpeedTolerance);
    BrokenTicks wrongSpeed;
    BrokenTicks wrongTimer;
    for (int n = 0; n <= row.durationTicks + 3; ++n) { // tick T + n
        placeOnGround(world, kEnemy, kEnemySpot);
        Commands cmds{};
        if (n == 0) {
            cmds[kUser] =
                viewAt(shots::eyeOf(world, kUser), {0.0f, 0.0f, 0.0f}, slowField().button());
        }
        cmds[kEnemy] = runCmd();
        world.tick(cmds);
        REQUIRE((uses(world) != "") == (n == 0));
        const bool isSlow = n < row.durationTicks;
        wrongSpeed.add(n, !isNear(flatSpeed(world, kEnemy), full * (isSlow ? row.amount : 1.0f),
                                  kSpeedTolerance));
        const Area &area = world.state().areas[0];
        wrongTimer.add(n, isSlow ? area.ticksLeft != row.durationTicks - n
                                 : !rounds::sameBytes(area, Area{}));
    }
    CAPTURE(wrongSpeed.firstTick);
    CHECK(wrongSpeed.count == 0);
    CAPTURE(wrongTimer.firstTick);
    CHECK(wrongTimer.count == 0);
}

// Criteria A2b and R4, and the worry "the slow stays after the enemy leaves". The enemy runs along
// a line through the centre and has 40 ticks to reach a steady speed on each side of the edge.
TEST_CASE(
    "slow field: a running enemy has maxSpeed x amount inside and maxSpeed before and after") {
    SkillWorld round(slowField());
    World &world = round.world;
    const float maxSpeed = world.config().move.maxSpeed;
    setAreas(world, {areaOf(kCentre, kUser, kLong)});
    placeOnGround(world, kTeammate, {500.0f, 500.0f, 24.0f}); // out of the way
    placeOnGround(world, kEnemy, kCentre - glm::vec3(slowRadius() + 250.0f, 0.0f, 0.0f));
    placeOnGround(world, kUser, {-128.0f, -300.0f, 24.0f});
    int streak = 0; // ticks since the last crossing of the edge
    bool wasInside = false;
    int steadyTicks[3] = {}; // before, inside, after
    BrokenTicks wrong;
    for (int n = 1; playerOf(world, kEnemy).origin.x < slowRadius() + 250.0f; ++n) {
        REQUIRE(n < kLong);
        const float x = playerOf(world, kEnemy).origin.x;
        const bool isInside =
            glm::distance(playerOf(world, kEnemy).origin, kCentre) <= slowRadius();
        streak = isInside == wasInside ? streak + 1 : 0;
        wasInside = isInside;
        advance(world, kEnemy, runCmd());
        if (streak >= 40) {
            ++steadyTicks[isInside ? 1 : (x < 0.0f ? 0 : 2)];
            wrong.add(n, !isNear(flatSpeed(world, kEnemy),
                                 isInside ? maxSpeed * slowAmount() : maxSpeed, 1.0f));
        }
    }
    CHECK(steadyTicks[0] > 0);
    CHECK(steadyTicks[1] > 0);
    CHECK(steadyTicks[2] > 0);
    CAPTURE(wrong.firstTick);
    CHECK(wrong.count == 0);
}

// Criteria A2b and R4 and night choice 9, and the worries "two slows multiply" and "the slow holds
// on the ground only". The area is a sphere, so a height counts too.
TEST_CASE("slow field: one tick of an enemy (table: 10 areas and stances)") {
    const float radius = slowRadius();
    const float slow = slowAmount();
    REQUIRE(slow * slow < slow - 0.05f);
    struct Row {
        std::string name;
        std::vector<Area> areas;
        float factor;
        bool grounded = true;
        std::uint16_t buttons = 0;
    };
    const auto at = [](float x, float y, float z, int owner = kUser) {
        return areaOf(kCentre + glm::vec3(x, y, z), owner, kLong);
    };
    const std::vector<Row> rows = {
        {"no area", {}, 1.0f},
        {"inside the edge along Y", {at(0.0f, radius - 1.0f, 0.0f)}, slow},
        {"outside the edge along Y", {at(0.0f, radius + 1.0f, 0.0f)}, 1.0f},
        {"inside the edge along Z", {at(0.0f, 0.0f, radius - 1.0f)}, slow},
        {"outside the edge along Z", {at(0.0f, 0.0f, radius + 1.0f)}, 1.0f},
        {"two areas of one user", {at(0.0f, 0.0f, 0.0f), at(20.0f, 0.0f, 0.0f)}, slow},
        {"two areas of two users", {at(0.0f, 0.0f, 0.0f), at(20.0f, 0.0f, 0.0f, kTeammate)}, slow},
        {"out of the first area and in the second",
         {at(0.0f, radius + 50.0f, 0.0f), at(0.0f, 0.0f, 0.0f)},
         slow},
        {"in the air", {at(0.0f, 0.0f, 0.0f)}, slow, false},
        {"walking", {at(0.0f, 0.0f, 0.0f)}, slow, true, kButtonWalk},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        SkillWorld round(slowField());
        World &world = round.world;
        setAreas(world, row.areas);
        place(world, kEnemy, kCentre + glm::vec3(0.0f, 0.0f, row.grounded ? 0.0f : 40.0f),
              row.grounded);
        const MoveTuning &move = world.config().move;
        const float wish =
            move.maxSpeed * (row.buttons == kButtonWalk ? move.walkSpeedFactor : 1.0f);
        advance(world, kEnemy, runCmd(row.buttons));
        CHECK(isNear(flatSpeed(world, kEnemy), firstSpeed(world, wish, row.grounded) * row.factor,
                     kSpeedTolerance));
    }
}

// Criteria A4 and R4, and the worries "the slow holds for a teammate or for the owner" and "the
// slow ends when the owner dies". All six players run in one area. `round_test.cpp` has an owner
// that dies by a shot.
TEST_CASE("slow field: it slows the living enemies of its owner only (table: 2 owners alive and "
          "dead)") {
    for (const int owner : {kUser, kEnemy}) {
        CAPTURE(owner);
        for (const bool isOwnerAlive : {true, false}) {
            CAPTURE(isOwnerAlive);
            SkillWorld round(slowField());
            World &world = round.world;
            setAreas(world, {areaOf(kCentre, owner, kLong)});
            float y = -0.6f * slowRadius();
            for (const int slot : kActiveSlots) {
                placeOnGround(world, slot, kCentre + glm::vec3(0.0f, y, 0.0f));
                y += 0.24f * slowRadius();
            }
            if (!isOwnerAlive) {
                kill(world, owner);
            }
            rounds::advanceAll(world, runCmd());
            const float full = firstSpeed(world, world.config().move.maxSpeed);
            for (const int slot : kActiveSlots) {
                CAPTURE(slot);
                if (!playerOf(world, slot).alive) {
                    continue;
                }
                const bool isSlow = teamOf(slot) != teamOf(owner);
                CHECK(isNear(flatSpeed(world, slot), full * (isSlow ? slowAmount() : 1.0f),
                             kSpeedTolerance));
            }
        }
    }
}

// Criterion R5 and night choice 9, and the worry "the slow changes the footstep limit so a slowed
// runner makes footsteps". The limit stays at the walk speed of PLAN 6.
TEST_CASE("slow field: a slowed runner makes footsteps only above the walk speed") {
    constexpr int kTicks = 100;
    const float start = -0.9f * slowRadius();
    int slowedSteps = 0;
    int freeSteps = 0;
    for (const bool isSlow : {true, false}) {
        SkillWorld round(slowField());
        World &world = round.world;
        placeOnGround(world, kTeammate, {500.0f, 500.0f, 24.0f}); // out of the way
        placeOnGround(world, kUser, {-128.0f, -300.0f, 24.0f});
        if (isSlow) {
            setAreas(world, {areaOf(kCentre, kUser, kLong)});
        }
        placeOnGround(world, kEnemy, kCentre + glm::vec3(start, 0.0f, 0.0f));
        for (int tick = 1; tick <= kTicks; ++tick) {
            advance(world, kEnemy, runCmd());
            (isSlow ? slowedSteps : freeSteps) += eventCount(world, EventType::Footstep, kEnemy);
        }
        // Far enough for a footstep, and the slowed one is still in the area.
        const float x = playerOf(world, kEnemy).origin.x;
        REQUIRE(x - start > kFootstepDistance);
        REQUIRE((!isSlow || x < slowRadius()));
    }
    CHECK(freeSteps > 0);
    CHECK((slowedSteps > 0) == (slowAmount() > MoveTuning{}.walkSpeedFactor));
}

// Criterion A5, and the worries "a full array still starts the cooldown", "a full array overwrites
// the first area" and "an area that ends on this tick still blocks its place". A second world gets
// the same state and no button.
TEST_CASE("slow field: it takes the first free place of the array and does nothing without one "
          "(table: 5 arrays)") {
    constexpr int kNoPlace = -1;
    struct Row {
        std::string name;
        std::vector<std::size_t> freePlaces;
        int ending; // the place of an area with one tick left
        int taken;
    };
    const std::vector<Row> rows = {
        {"full", {}, kNoPlace, kNoPlace},
        {"one free place", {7}, kNoPlace, 7},
        {"the last place is free", {std::size_t{kMaxAreas} - 1}, kNoPlace, kMaxAreas - 1},
        {"two free places", {5, 9}, kNoPlace, 5},
        {"an area ends on the tick of the press", {}, 3, 3},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        SkillWorld round(slowField());
        World &world = round.world;
        editState(world, [&row](WorldState &state) {
            for (std::size_t i = 0; i < state.areas.size(); ++i) {
                const auto x = static_cast<float>(i);
                state.areas[i] = areaOf({x, 800.0f, 24.0f}, kTeammate, kLong);
            }
            for (const std::size_t place : row.freePlaces) {
                state.areas[place] = Area{};
            }
            if (row.ending != kNoPlace) {
                state.areas[static_cast<std::size_t>(row.ending)].ticksLeft = 1;
            }
        });
        if (row.taken == kNoPlace) {
            checkNoUse(world, slowField());
            CHECK(activeAreas(world) == kMaxAreas);
            continue;
        }
        World idle = world;
        advance(idle);
        useSkill(world, slowField());
        CHECK(cooldownOf(world, slowField()) == slowField().row().cooldownTicks);
        for (int i = 0; i < kMaxAreas; ++i) {
            CAPTURE(i);
            const Area &area = world.state().areas[static_cast<std::size_t>(i)];
            if (i == row.taken) {
                CHECK(area.owner == kUser);
                CHECK(area.ticksLeft == slowField().row().durationTicks);
            } else {
                CHECK(rounds::sameBytes(area, idle.state().areas[static_cast<std::size_t>(i)]));
            }
        }
    }
}
