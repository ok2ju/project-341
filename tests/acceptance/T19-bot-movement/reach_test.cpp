#include <doctest/doctest.h>

#include "bots/nav_graph.h"
#include "bots/path_follower.h"
#include "map/map.h"
#include "sim/limits.h"
#include "sim/trace.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "follow.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <vector>

using namespace p341;
using namespace follow;

namespace {

// The catwalks of arena01, by the bounds of PLAN 7.
const nav::Bounds kNorthCatwalk{{-1152.0f, 1408.0f, 176.0f}, {-320.0f, 1536.0f, 192.0f}};
const nav::Bounds kSouthCatwalk{{320.0f, -1536.0f, 176.0f}, {1152.0f, -1408.0f, 192.0f}};

// The node on the top of the catwalk that is nearest to the centre of the top.
int catwalkNode(const MapData &map, const NavGraph &graph, nav::Bounds bounds) {
    const int brush = nav::brushWith(map, bounds);
    REQUIRE(brush >= 0);
    const std::vector<int> top = nav::nodesOn(map, graph, brush);
    REQUIRE_FALSE(top.empty());
    const glm::vec3 centre((bounds.mins.x + bounds.maxs.x) * 0.5f,
                           (bounds.mins.y + bounds.maxs.y) * 0.5f, bounds.maxs.z - kPlayerMins.z);
    const int node = *std::min_element(top.begin(), top.end(), [&](int a, int b) {
        return glm::distance(nav::originOf(graph, a), centre) <
               glm::distance(nav::originOf(graph, b), centre);
    });
    // The worry "the catwalk goal is the node under the catwalk".
    REQUIRE(nav::restsOn(nav::originOf(graph, node).z, bounds.maxs.z));
    return node;
}

// The spawn point with the spawn index 0 on `side`.
const SpawnPoint &firstSpawn(const MapData &map, int side) {
    const auto spawn = std::find_if(map.spawns.begin(), map.spawns.end(),
                                    [side](const SpawnPoint &point) { return point.side == side; });
    REQUIRE(spawn != map.spawns.end());
    return *spawn;
}

} // namespace

// Criterion A1 (PLAN 12, T19; decision 335) and the worries "a reach test passes on an empty path
// with no check of the position", "the player starts on the goal", "every spawn index uses the
// same spawn point", "the zone goal is outside the zone" and "the 30 s limit is longer than
// 30 * kTickRate ticks". Team A is on side 0, so slot 0 walks from the spawn points of side 0 and
// slot 5 from those of side 1. The other player waits on its spawn point with the index 0.
TEST_CASE("reach: the follower reaches the zone and both lane points and both catwalks from "
          "every spawn point of arena01 within 30 s each (table: 10 spawn points x 5 goals)") {
    const MapData &map = nav::arena();
    const NavGraph &graph = nav::arenaGraph();
    REQUIRE(map.spawns.size() == static_cast<std::size_t>(kMaxPlayers));
    REQUIRE(map.zone.has_value());
    World world;
    startWorld(world, map, neutralMatchConfig());
    const int north = catwalkNode(map, graph, kNorthCatwalk);
    const int south = catwalkNode(map, graph, kSouthCatwalk);

    std::vector<glm::vec3> starts;
    for (const SpawnPoint &spawn : map.spawns) {
        REQUIRE(std::find(starts.begin(), starts.end(), spawn.origin) == starts.end());
        starts.push_back(spawn.origin);
        const int slot = spawn.side == 0 ? 0 : kMaxTeamSize;
        const int other = spawn.side == 0 ? kMaxTeamSize : 0;
        const int start = nav::spawnNode(graph, spawn);
        const int zone = nav::nearestZoneNode(map, graph, navTravelTimes(graph, start));

        struct Goal {
            const char *name;
            int node;
            bool isZone;
        };
        const std::array<Goal, 5> goals = {{
            {"the zone", zone, true},
            {"lane point 0", nav::laneNode(map, graph, 0), false},
            {"lane point 1", nav::laneNode(map, graph, 1), false},
            {"the north catwalk", north, false},
            {"the south catwalk", south, false},
        }};
        for (const Goal &goal : goals) {
            CAPTURE(nav::text(spawn.origin));
            CAPTURE(goal.name);
            const glm::vec3 target = nav::originOf(graph, goal.node);
            players::placeOnGround(world, other, firstSpawn(map, 1 - spawn.side).origin);
            players::placeOnGround(world, slot, spawn.origin);
            REQUIRE(playerOf(world, slot).origin == spawn.origin);
            REQUIRE_FALSE(hasReached(playerOf(world, slot), target));

            PathFollower follower;
            follower.reset(slot, -1);
            const Trip trip = travel(world, follower, graph, slot, goal.node, kArenaLimitTicks);
            checkArrival(trip);
            if (goal.isZone && trip.reached) {
                CHECK(boxOverlapsBrush(*map.zone, playerOf(world, slot).origin, kPlayerMins,
                                       kPlayerMaxs));
            }
        }
    }
}
