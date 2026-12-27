#include <doctest/doctest.h>

#include "map/map.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include <array>
#include <cstdint>
#include <string>

using namespace p341;

// The round rules and the zone rules of World that no acceptance test of T10 or T11 covers.

namespace {

using PerTeam = std::array<std::int32_t, kTeamCount>;

MapData flatRoom() {
    MapResult result = loadMap(std::string(P341_SUPPORT_MAP_DIR) + "/flat.map");
    REQUIRE_MESSAGE(result.ok, result.message);
    return result.map;
}

void idleTick(World &world) {
    const std::array<UserCmd, kMaxPlayers> cmds{};
    world.tick(cmds);
}

} // namespace

// PLAN 8, result rule 1 comes before every rule that reads a zone counter.
TEST_CASE("world: two dead teams draw also when one team has the higher zone counter") {
    const MapData map = flatRoom();
    for (const PerTeam &zoneCounter : {PerTeam{3, 2}, PerTeam{2, 3}}) {
        CAPTURE(zoneCounter[0]);
        World world;
        REQUIRE(world.load(map, neutralMatchConfig(), 1).ok);
        idleTick(world);
        WorldState state = world.state();
        REQUIRE(state.phase == MatchPhase::Playing);
        for (PlayerState &player : state.players) {
            player.alive = false;
        }
        state.zoneCounter = zoneCounter;
        world.restoreState(state);

        idleTick(world);
        CHECK(world.state().phase == MatchPhase::RoundEnd);
        CHECK(world.state().lastResult == RoundResult::Draw);
        CHECK(world.state().roundsWon == PerTeam{0, 0});
    }
}

// PLAN 8, "Match values", and decision 245.
TEST_CASE("world: solo has no round timer") {
    const MapData map = flatRoom();
    MatchConfig config = neutralMatchConfig();
    config.solo = true;
    World world;
    REQUIRE(world.load(map, config, 1).ok);
    for (int tick = 1; tick <= 3; ++tick) {
        CAPTURE(tick);
        idleTick(world);
        CHECK(world.state().phase == MatchPhase::Playing);
        CHECK(world.state().roundTimer == 0);
    }
}

// Decision 251. The flat room has no zone, so the load shows that the zone is off.
TEST_CASE("world: a negative zoneWinTicks switches the zone off") {
    const MapData map = flatRoom();
    MatchConfig config = neutralMatchConfig();
    config.zoneWinTicks = -1;
    config.zoneUnlockTicks = 1;
    World world;
    const LoadResult result = world.load(map, config, 1);
    REQUIRE_MESSAGE(result.ok, result.message);
    for (int tick = 1; tick <= 3; ++tick) {
        CAPTURE(tick);
        idleTick(world);
        CHECK(world.state().phase == MatchPhase::Playing);
        CHECK_FALSE(world.state().zoneUnlocked);
        CHECK(world.state().zoneCounter == PerTeam{0, 0});
    }
}

// PLAN 7: the player box overlaps the volume. On the floor the top of the box is at Z 56, and at
// Z 40 when the player crouches.
TEST_CASE("world: a crouched player is not in a zone that starts above its box") {
    MapData map = flatRoom();
    // The half of the room with X below 0, above Z 48. Slot 0 is on that side and slot 5 is not.
    Brush zone;
    zone.planes = {{.normal = {0.0f, 0.0f, -1.0f}, .dist = -48.0f},
                   {.normal = {1.0f, 0.0f, 0.0f}, .dist = 0.0f}};
    map.zone = zone;
    MatchConfig config = neutralMatchConfig();
    config.zoneUnlockTicks = 1;
    config.zoneWinTicks = 50;
    for (const bool isCrouched : {false, true}) {
        CAPTURE(isCrouched);
        World world;
        REQUIRE(world.load(map, config, 1).ok);
        std::array<UserCmd, kMaxPlayers> cmds{};
        cmds[0].buttons = isCrouched ? kButtonCrouch : 0;
        for (int tick = 1; tick <= 3; ++tick) { // the unlock tick and two more
            world.tick(cmds);
        }
        REQUIRE(world.state().players[0].crouched == isCrouched);
        CHECK(world.state().zoneCounter == (isCrouched ? PerTeam{0, 0} : PerTeam{2, 0}));
    }
}
