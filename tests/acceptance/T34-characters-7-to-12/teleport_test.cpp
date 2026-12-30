#include "newcomers.h"

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace newcomers;
using skills::useSkill;
using skills::viewAt;
using skills::viewCmd;

// The effect `Teleport` with its three deliveries: `AimPoint` (Blink), `Back` (Flicker) and
// `AimAlly` (Relay).

namespace {

constexpr glm::vec3 kSpot{-200.0f, 0.0f, 24.0f};

const std::vector<Skill> &teleports() {
    static const std::vector<Skill> kSkills{blink(), flicker(), relay()};
    return kSkills;
}

// Every skill goes to the east: Blink to the floor 370 units away, Flicker backward, and Relay to a
// teammate 400 units away.
constexpr float kBlinkWay = 370.0f;
constexpr float kRelayWay = 400.0f;

UserCmd eastward(const World &world, const Skill &skill) {
    const glm::vec3 origin = playerOf(world, kUser).origin;
    const glm::vec3 eye = shots::eyeOf(world, kUser);
    switch (skill.row().delivery) {
    case SkillDelivery::AimPoint:
        return viewAt(eye, {origin.x + kBlinkWay, origin.y, 0.0f});
    case SkillDelivery::AimAlly:
        return viewAt(eye, playerOf(world, kTeammate).origin);
    default:
        return viewCmd(180.0f, 0.0f);
    }
}

// The user at `kSpot` and the teammate that Relay needs. Everybody else is far away.
void stageTeleport(World &world, const Skill &skill) {
    sendAwayAllBut(world, {});
    placeOnGround(world, kUser, kSpot);
    if (skill.row().delivery == SkillDelivery::AimAlly) {
        placeOnGround(world, kTeammate, kSpot + glm::vec3(kRelayWay, 0.0f, 0.0f));
    }
}

float wayOf(const Skill &skill) {
    switch (skill.row().delivery) {
    case SkillDelivery::AimPoint:
        return kBlinkWay;
    case SkillDelivery::AimAlly:
        return kRelayWay - 30.0f; // the two boxes touch
    default:
        return skill.row().range;
    }
}

} // namespace

// Criterion R10, and the worries "stops at once on a flat floor" and "its event shows only one
// end".
TEST_CASE("teleport: in the open the user is at its goal and keeps its velocity (table: 3 skills "
          "standing and crouched)") {
    for (const Skill &skill : teleports()) {
        for (const bool isCrouched : {false, true}) {
            CAPTURE(skill.name);
            CAPTURE(isCrouched);
            SkillWorld round(skill);
            World &world = round.world;
            stageTeleport(world, skill);
            placeOnGround(world, kUser, kSpot, isCrouched);
            UserCmd cmd = eastward(world, skill);
            cmd.buttons = isCrouched ? kButtonCrouch : std::uint16_t{0};
            useSkill(world, skill, cmd);
            const GameEvent event = useEvent(world);
            const PlayerState &user = playerOf(world, kUser);
            CHECK(event.pos == kSpot);
            CAPTURE(movement::vec(event.pos2));
            // The flat ray of a crouched user stops up to 0.4 units before its point.
            CHECK(isNearVector(event.pos2, kSpot + glm::vec3(wayOf(skill), 0.0f, 0.0f), 0.5f));
            CHECK(isNearVector(user.origin, event.pos2, 0.1f)); // no move of its own
            CHECK(isOnFloor(user, 0.0f));
            CHECK(user.crouched == isCrouched);
            if (skill.row().delivery == SkillDelivery::AimAlly) {
                CHECK(touchesAlongX(user, playerOf(world, kTeammate)));
            }
            CHECK(isClear(world));
        }
    }
}

// Criterion R10: the velocity, in the air, where no friction takes a part of it. `pos2` is the
// place before the move of the same tick.
TEST_CASE("teleport: it keeps the velocity and the move of the tick comes after it (table: 3 "
          "skills)") {
    constexpr glm::vec3 kVelocity{0.0f, 250.0f, 90.0f};
    for (const Skill &skill : teleports()) {
        CAPTURE(skill.name);
        SkillWorld round(skill);
        World &world = round.world;
        stageTeleport(world, skill);
        placeInAir(world, kUser, kSpot + kUpward * 100.0f);
        shots::editPlayer(world, kUser, [&](PlayerState &player) { player.velocity = kVelocity; });
        const glm::vec3 before = playerOf(world, kUser).origin;
        const UserCmd cmd = eastward(world, skill);
        World idle = world;
        advance(idle, kUser, cmd);
        useSkill(world, skill, cmd);
        const GameEvent event = useEvent(world);
        CHECK(event.pos == before);
        CHECK(event.pos2.x > before.x + 200.0f);
        CHECK(playerOf(world, kUser).velocity == playerOf(idle, kUser).velocity);
        CHECK(isNearVector(playerOf(world, kUser).origin - event.pos2,
                           playerOf(idle, kUser).origin - before, 0.01f));
    }
}

// Criterion R10: in the air the way of Flicker is exactly its range, and a wall as an aim point.
TEST_CASE("teleport: the goal of Flicker is its range and the goal of Blink is its point raised") {
    SkillWorld back(flicker());
    sendAwayAllBut(back.world, {});
    placeInAir(back.world, kUser, {0.0f, 0.0f, 200.0f});
    useSkill(back.world, flicker(), viewCmd(30.0f, 50.0f)); // the pitch does not count
    CHECK(isNearVector(
        useEvent(back.world).pos2,
        glm::vec3(0.0f, 0.0f, 200.0f) - viewForward(30.0f, 0.0f) * flicker().row().range, 0.1f));

    SkillWorld open(blink());
    sendAwayAllBut(open.world, {});
    placeInAir(open.world, kUser, {0.0f, 0.0f, 200.0f});
    const UserCmd level = viewCmd(0.0f, 0.0f); // the ray ends in the air at the range
    const glm::vec3 point = roster::aimedPoint(open.world, blink(), level);
    REQUIRE(isNear(point.x, blink().row().range, 0.1f));
    useSkill(open.world, blink(), level);
    CHECK(isNearVector(useEvent(open.world).pos2, point + kUpward * kTeleportRise, 0.1f));
}

// Criterion R11 (PLAN 7, decision 157), and the worry "a teleport puts the user into a wall or a
// player". Something stands in the way at X `kStopX`.
TEST_CASE("teleport: what blocks a player stops it short and nothing else does (table: 3 skills "
          "and 7 rows)") {
    constexpr float kStopX = 0.0f; // the west face of what stands there
    struct Row {
        std::string name;
        std::string brushes;
        int blocker; // the slot of a player whose west face is there, or -1
        bool isDead;
        bool isStopped;
    };
    const auto wall = [](float low, float high) {
        return movement::box({kStopX, -100.0f, low}, {kStopX + 16.0f, 100.0f, high}, "wall");
    };
    const std::vector<Row> rows = {
        {"nothing", "", -1, false, false},
        {"a wall with a gap over it", wall(0.0f, 45.0f), -1, false, true},
        {"a low ceiling", wall(50.0f, 200.0f), -1, false, true},
        {"a teammate", "", kSecondTeammate, false, true},
        {"an enemy", "", kEnemy, false, true},
        {"a dead enemy", "", kEnemy, true, false},
        {"a step of 16", wall(0.0f, 16.0f), -1, false, false},
    };
    for (const Skill &skill : teleports()) {
        for (const Row &row : rows) {
            CAPTURE(skill.name);
            CAPTURE(row.name);
            // The ray of Relay goes down to the teammate, so it needs a lower wall.
            const bool isLowWall =
                row.brushes == wall(0.0f, 45.0f) && skill.row().delivery == SkillDelivery::AimAlly;
            SkillWorld round(skills::skillConfig(skill.character),
                             skills::arena(isLowWall ? wall(0.0f, 30.0f) : row.brushes));
            World &world = round.world;
            stageTeleport(world, skill);
            if (row.blocker >= 0) {
                placeOnGround(world, row.blocker, {kStopX + 15.0f, 0.0f, 24.0f});
                if (row.isDead) {
                    kill(world, row.blocker);
                }
            }
            UserCmd cmd = eastward(world, skill);
            // The ray of the aim must pass the wall, so that the box is what stops.
            const glm::vec3 eye = shots::eyeOf(world, kUser);
            const bool isRayFree = skill.row().delivery != SkillDelivery::AimPoint ||
                                   roster::aimedPoint(world, skill, cmd).x > kStopX + 50.0f;
            if (!isRayFree) {
                cmd = viewAt(eye, {kStopX + 100.0f, 0.0f, eye.z - 1.0f});
            }
            useSkill(world, skill, cmd);
            const PlayerState &user = playerOf(world, kUser);
            const float expected = row.isStopped ? kStopX - 15.0f : kSpot.x + wayOf(skill);
            CAPTURE(user.origin.x);
            CHECK(isNear(user.origin.x, expected, 0.3f));
            CHECK(isClear(world));
            CHECK(skills::cooldownOf(world, skill) == skill.row().cooldownTicks);
        }
    }
}

// Criterion R11: a ceiling right above the user stops the way up, and the way down is as long as
// the way up was. The user is in the air, so no floor hides a longer way down.
TEST_CASE("teleport: under a ceiling the way down is as short as the way up") {
    constexpr float kGap = 5.0f;
    REQUIRE(kGap < MoveTuning{}.stepHeight);
    constexpr glm::vec3 kAir{0.0f, 0.0f, 200.0f};
    const float ceiling = kAir.z + kPlayerMaxs.z + kGap;
    SkillWorld round(skills::skillConfig(flicker().character),
                     skills::arena(movement::box({-500.0f, -100.0f, ceiling},
                                                 {100.0f, 100.0f, ceiling + 16.0f}, "wall")));
    World &world = round.world;
    sendAwayAllBut(world, {});
    placeInAir(world, kUser, kAir);
    useSkill(world, flicker(), viewCmd(0.0f, 0.0f));
    CHECK(isNearVector(useEvent(world).pos2, kAir - glm::vec3(flicker().row().range, 0.0f, 0.0f),
                       0.1f));
    CHECK(isClear(world));
}

// Criterion R11: the box is the one of the stance. A beam hangs over the way, between the top of a
// raised crouched box and the top of a raised standing one.
TEST_CASE("teleport: a crouched user passes under a beam that stops a standing one") {
    constexpr float kBeamX = -184.0f; // the east face
    const float low = 24.0f + MoveTuning{}.stepHeight + (kPlayerCrouchMaxZ + kPlayerMaxs.z) * 0.5f;
    const std::string beam =
        movement::box({kBeamX - 16.0f, -100.0f, low}, {kBeamX, 100.0f, 200.0f}, "wall");
    REQUIRE(flicker().row().range > -kBeamX + 50.0f);
    for (const bool isCrouched : {false, true}) {
        CAPTURE(isCrouched);
        SkillWorld round(skills::skillConfig(flicker().character), skills::arena(beam));
        World &world = round.world;
        sendAwayAllBut(world, {});
        placeOnGround(world, kUser, {0.0f, 0.0f, 24.0f}, isCrouched);
        UserCmd cmd = viewCmd(0.0f, 0.0f);
        cmd.buttons = isCrouched ? kButtonCrouch : std::uint16_t{0};
        useSkill(world, flicker(), cmd);
        const float expected = isCrouched ? -flicker().row().range : kBeamX + kPlayerMaxs.x;
        CHECK(isNear(useEvent(world).pos2.x, expected, 0.3f));
        CHECK(isClear(world));
    }
}

// Criterion R11: the ray of Blink ends on the ramp, and the way there leads along the ramp. The
// second start is on the ramp itself.
TEST_CASE("teleport: a ramp does not stop a Blink to a point on it (table: 2 starts)") {
    for (const float startX : {-100.0f, 60.0f}) {
        CAPTURE(startX);
        SkillWorld round(skills::skillConfig(blink().character), rampArena());
        World &world = round.world;
        sendAwayAllBut(world, {});
        // A box on a slope of 1 in 2 touches it with its east edge.
        const float floor = startX < 0.0f ? 0.0f : rampZ(startX + 15.0f);
        placeInAir(world, kUser, {startX, 0.0f, floor + 24.0f + 0.2f});
        rounds::idle(world, 20);
        REQUIRE(playerOf(world, kUser).grounded);
        const float goalX = startX + 130.0f;
        const glm::vec3 point{goalX, 0.0f, rampZ(goalX)};
        useSkill(world, blink(), viewAt(shots::eyeOf(world, kUser), point));
        const glm::vec3 end = useEvent(world).pos2;
        CAPTURE(movement::vec(end));
        CHECK(end.x > startX + 90.0f);
        CHECK(end.x < goalX + 1.0f);
        CHECK(isClear(world));
    }
}

// Criterion R11: a teleport that cannot move at all is used up, like a Dash against a wall.
TEST_CASE("teleport: it counts as used when the user cannot move (table: Blink and Flicker)") {
    for (const Skill &skill : {blink(), flicker()}) {
        CAPTURE(skill.name);
        SkillWorld round(skills::skillConfig(skill.character), skills::wallArena());
        World &world = round.world;
        sendAwayAllBut(world, {});
        // The east face touches the wall.
        placeOnGround(world, kUser, {-15.0f - kTraceStopDistance, 0.0f, 24.0f});
        const glm::vec3 origin = playerOf(world, kUser).origin;
        useSkill(world, skill, viewCmd(skill.name == "Blink" ? 0.0f : 180.0f, 0.0f));
        CHECK(isNearVector(playerOf(world, kUser).origin, origin, 0.1f));
        CHECK(isNearVector(useEvent(world).pos2, origin, 0.1f));
        CHECK(skills::cooldownOf(world, skill) == skill.row().cooldownTicks);
        CHECK(isClear(world));
    }
}

// Criterion R12, and the worry "a teleport puts the user into a wall or a player or outside the
// map". Every view starts from another spawn point of `arena01`, and the other players stand on
// their own. For Relay the teammate is near the user, in the direction of the view.
TEST_CASE("teleport: it never ends in a brush or in a player or outside arena01 (table: 3 skills "
          "and 80 views)") {
    const MapData map = movement::arenaMap();
    for (const Skill &skill : teleports()) {
        CAPTURE(skill.name);
        MatchConfig config = neutralMatchConfig();
        config.teamSize = kMaxTeamSize;
        config.skillsOn = true;
        config.characters[kUser] = skill.character;
        World start;
        shots::startPlaying(start, map, config);
        int uses = 0;
        int journeys = 0;
        for (int view = 0; view < 80; ++view) {
            const float yaw = -180.0f + 45.0f * static_cast<float>(view % 8) + 7.0f;
            const float pitch = -45.0f + 20.0f * static_cast<float>(view % 5);
            CAPTURE(view);
            CAPTURE(yaw);
            CAPTURE(pitch);
            World world = start;
            const auto spawn = static_cast<std::size_t>(view) % map.spawns.size();
            // Off the spawn point, so that nobody stands inside another player.
            const glm::vec3 spot = map.spawns[spawn].origin + glm::vec3(0.0f, 0.0f, 60.0f);
            placeInAir(world, kUser, spot);
            if (!isClear(world)) {
                continue;
            }
            if (skill.row().delivery == SkillDelivery::AimAlly) {
                const glm::vec3 to = traceBox(map, spot, spot + viewForward(yaw, 0.0f) * 600.0f,
                                              kPlayerMins, kPlayerMaxs)
                                         .end;
                placeInAir(world, kTeammate, to);
                if (!isClear(world)) {
                    continue;
                }
            }
            const UserCmd cmd = skill.row().delivery == SkillDelivery::AimAlly
                                    ? viewAt(shots::eyeOf(world, kUser),
                                             playerOf(world, kTeammate).origin, skill.button())
                                    : viewCmd(yaw, pitch, skill.button());
            advance(world, kUser, cmd);
            if (skills::uses(world) != skills::useOf(skill)) {
                continue; // Relay with its teammate behind an edge
            }
            ++uses;
            const GameEvent event = useEvent(world);
            journeys += glm::distance(event.pos, event.pos2) > 60.0f ? 1 : 0;
            CHECK(isClear(world));
            for (int n = 0; n < 5; ++n) {
                advance(world);
            }
            CHECK(isClear(world));
        }
        CAPTURE(uses);
        CAPTURE(journeys);
        CHECK(uses >= 60);
        CHECK(journeys > uses / 2); // most of them go somewhere
    }
}
