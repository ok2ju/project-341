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

// The round rules of World that no acceptance test of T10 covers.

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
