#include <doctest/doctest.h>

#include "players.h"

#include <algorithm>

using namespace p341;
using namespace movement;
using namespace players;

namespace {

// From assets/maps/boost01.map: the block is X -320 to -192, Y -64 to 64, Z 0 to 96. The spawn
// points of side 0 are (-384, -48, 24) and (-384, 48, 24).
constexpr float kBlockTop = 96.0f;
constexpr glm::vec3 kBesideBlock(-336.0f, -48.0f, 24.0f); // the box is 1 unit west of the block

// PLAN 6: jump height 45.56 units, +-0.1. A player at rest on the floor has origin Z 24 to 24.1.
constexpr float kHighestJumpZ = 24.1f + 45.56f + 0.1f;

} // namespace

// Criterion A2 and decision 127: the boost. Slots 0 and 1 are teammates.
TEST_CASE("boost: a jump reaches the block top of boost01 from the head of a teammate only") {
    const MapData map = loaded(P341_ASSET_DIR "/maps/boost01.map");
    MatchConfig config = neutralMatchConfig();
    config.teamSize = 2;
    World world;
    loadWorld(world, map, config);

    SUBCASE("from the head of slot 0, slot 1 lands on the block") {
        placeOnGround(world, kMover, kBesideBlock);
        const PlayerState start = playerOf(world, kMover);
        placeOnGround(world, kTeammate, headOf(start));

        BrokenTicks overlaps;
        BrokenTicks pushes;
        int jumps = 0;
        int onBlockTicks = 0;
        // Tick 0 presses jump. The 125 ticks after it only hold forward.
        for (int tick = 0; tick <= 125; ++tick) {
            advance(world, kTeammate, forwardCmd(0.0f, tick == 0 ? kButtonJump : std::uint16_t{0}));
            overlaps.add(tick, overlapCount(world) > 0);
            pushes.add(tick, !hasSameMotion(playerOf(world, kMover), start));
            jumps += eventCount(world, EventType::Jump, kTeammate);
            if (tick > 0 && isOnFloor(playerOf(world, kTeammate), kBlockTop)) {
                ++onBlockTicks;
            }
        }
        INFO("slot 1: ", text(playerOf(world, kTeammate)));
        CHECK(jumps == 1); // a player on a head is grounded, so the press is a jump
        CHECK(onBlockTicks > 0);
        CAPTURE(overlaps.firstTick);
        CHECK(overlaps.count == 0);
        CAPTURE(pushes.firstTick);
        CHECK(pushes.count == 0);
    }
    SUBCASE("from the floor, slot 1 never rises above one jump") {
        // Slot 0 stands on its spawn point, 48 units west of slot 1.
        placeOnGround(world, kTeammate, kBesideBlock);
        BrokenTicks overlaps;
        int jumps = 0;
        float highestZ = 0.0f;
        for (int tick = 1; tick <= 500; ++tick) {
            advance(world, kTeammate,
                    forwardCmd(0.0f, tick % 2 == 1 ? kButtonJump : std::uint16_t{0}));
            overlaps.add(tick, overlapCount(world) > 0);
            jumps += eventCount(world, EventType::Jump, kTeammate);
            highestZ = std::max(highestZ, playerOf(world, kTeammate).origin.z);
        }
        INFO("slot 1: ", text(playerOf(world, kTeammate)));
        CHECK(jumps > 1); // it did jump
        CHECK(highestZ <= kHighestJumpZ);
        CAPTURE(overlaps.firstTick);
        CHECK(overlaps.count == 0);
    }
}
