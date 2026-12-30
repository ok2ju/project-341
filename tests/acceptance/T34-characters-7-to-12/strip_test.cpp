#include "newcomers.h"

#include <cmath>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace newcomers;
using skills::useSkill;
using skills::viewCmd;

// The delivery `Line`: where the strip goes and who is inside it. Tar is its one row.

namespace {

constexpr glm::vec3 kStart{-300.0f, 0.0f, 24.0f};

glm::vec3 flat(float yaw) { return viewForward(yaw, 0.0f); }
glm::vec3 leftOf(float yaw) { return -viewRight(yaw); }

} // namespace

// Criterion R4.
TEST_CASE("strip: it starts at the user and runs along the yaw at any pitch (table: 4 yaws and 3 "
          "pitches)") {
    const SkillRow row = tar().row();
    REQUIRE(row.delivery == SkillDelivery::Line);
    for (const float yaw : {0.0f, 30.0f, 135.0f, -90.0f}) {
        for (const float pitch : {-89.0f, 0.0f, 60.0f}) {
            CAPTURE(yaw);
            CAPTURE(pitch);
            SkillWorld round(tar());
            World &world = round.world;
            sendAwayAllBut(world, {});
            placeOnGround(world, kUser, {0.0f, 0.0f, 24.0f});
            // Players of both teams stand in the way and stop nothing.
            placeOnGround(world, kEnemy, glm::vec3(0.0f, 0.0f, 24.0f) + flat(yaw) * 100.0f);
            placeOnGround(world, kTeammate, glm::vec3(0.0f, 0.0f, 24.0f) + flat(yaw) * 200.0f);
            const glm::vec3 origin = playerOf(world, kUser).origin;
            useSkill(world, tar(), viewCmd(yaw, pitch));
            REQUIRE(skills::activeAreas(world) == 1);
            const Area &area = world.state().areas[0];
            CHECK(area.origin == origin);
            CHECK(isNearVector(area.way, flat(yaw) * row.range));
            CHECK(int{area.owner} == kUser);
            CHECK(int{area.skill} == int{tar().id()});
            CHECK(area.ticksLeft == row.durationTicks);
            CHECK(useEvent(world).pos == origin);
            CHECK(isNearVector(useEvent(world).pos2, origin + flat(yaw) * row.range));
        }
    }
}

// Criterion R4, and the worry "a strip slows behind a wall". The wall is X 0 to 16.
TEST_CASE("strip: a wall ends it and nobody behind the wall is slowed") {
    SkillWorld round(skills::skillConfig(tar().character), skills::wallArena());
    World &world = round.world;
    sendAwayAllBut(world, {});
    placeOnGround(world, kUser, kStart);
    useSkill(world, tar());
    const Area &area = world.state().areas[0];
    REQUIRE(-kStart.x + 100.0f < tar().row().range);
    CHECK(isNearVector(area.way, {-kStart.x, 0.0f, 0.0f}, 0.1f));
    CHECK(isNearVector(useEvent(world).pos2, {0.0f, 0.0f, 24.0f}, 0.1f));
    for (const float x : {-40.0f, 60.0f}) {
        CAPTURE(x);
        placeOnGround(world, kEnemy, {x, 0.0f, 24.0f});
        World without = world;
        skills::setAreas(without, {});
        const float factor = x < 0.0f ? tar().row().amount : 1.0f;
        CHECK(isNear(firstGain(world, kEnemy), firstGain(without, kEnemy) * factor, 0.01f));
    }
}

// Criterion R5, and the worry "a strip slows outside its box". Each limit from both sides. The
// player is in the air, so only the place of its origin counts.
TEST_CASE("strip: an enemy inside its box is slowed and one outside is not (table: 6 limits from "
          "both sides at 3 yaws)") {
    const SkillRow row = tar().row();
    const float length = row.range;
    const float half = row.radius;
    struct Row {
        std::string name;
        glm::vec3 inside; // along the strip, to its left and up
        glm::vec3 outward;
    };
    const std::vector<Row> rows = {
        {"the start", {0.0f, 0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}},
        {"the far end", {length, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}},
        {"the left side", {length * 0.5f, half, 0.0f}, {0.0f, 1.0f, 0.0f}},
        {"the right side", {length * 0.5f, -half, 0.0f}, {0.0f, -1.0f, 0.0f}},
        {"above", {length * 0.5f, 0.0f, half}, {0.0f, 0.0f, 1.0f}},
        {"below", {length * 0.5f, 0.0f, -half}, {0.0f, 0.0f, -1.0f}},
        // The corner is farther from the line than `radius`, so the strip is a box.
        {"a far corner", {length, half, half}, {1.0f, 0.0f, 0.0f}},
    };
    for (const float yaw : {0.0f, 30.0f, -120.0f}) {
        CAPTURE(yaw);
        SkillWorld round(tar());
        World &world = round.world;
        sendAwayAllBut(world, {});
        const glm::vec3 origin = glm::vec3(0.0f, 0.0f, 200.0f) - flat(yaw) * (length * 0.5f);
        World without = world;
        skills::setAreas(world, {stripOf(tar(), origin, flat(yaw) * length, kUser, 100)});
        for (const Row &place : rows) {
            for (const float beyond : {-0.5f, 0.5f}) {
                CAPTURE(place.name);
                CAPTURE(beyond);
                // Half a unit inside of each limit that the row names.
                glm::vec3 spot = place.inside + place.outward * beyond;
                if (place.name == "a far corner") {
                    spot -= glm::vec3(0.0f, 0.5f, 0.5f);
                }
                const glm::vec3 at =
                    origin + flat(yaw) * spot.x + leftOf(yaw) * spot.y + kUpward * spot.z;
                for (const int slot : {kEnemy, kTeammate, kUser}) {
                    CAPTURE(slot);
                    World with = world;
                    World plain = without;
                    placeInAir(with, slot, at);
                    placeInAir(plain, slot, at);
                    const float normal = firstGain(plain, slot);
                    REQUIRE(normal > 1.0f);
                    const bool isSlowed = slot == kEnemy && beyond < 0.0f;
                    CHECK(isNear(firstGain(with, slot), normal * (isSlowed ? row.amount : 1.0f),
                                 0.01f));
                }
            }
        }
    }
}
