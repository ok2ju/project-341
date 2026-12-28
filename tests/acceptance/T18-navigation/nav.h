#pragma once

// Helpers for the tests of T18: the graph of arena01, small closed rooms on the 32-unit grid, and
// the checks that a test does itself, so that it does not trust the code that it tests.

#include <doctest/doctest.h>

#include "bots/nav_graph.h"
#include "map/map.h"
#include "sim/match_config.h"
#include "sim/trace.h"
#include "sim/view.h"
#include "sim/world_state.h"

#include "acceptance/T06-player-movement/fixture_maps.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <queue>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nav {

inline constexpr float kTimeTolerance = 0.001f; // seconds, plan.md
inline constexpr float kLengthTolerance = 0.1f; // units, for a sum of distances
inline constexpr float kRestHeight = 0.25f; // plan.md: a node is at most this far over its floor
inline constexpr float kSpawnNodeDistance = 1.0f; // plan.md: from a spawn point to its node
inline constexpr glm::vec3 kRay(0.0f);            // mins and maxs of a ray

// The ledges of arena01, by the bounds of PLAN 7.
struct Bounds {
    glm::vec3 mins;
    glm::vec3 maxs;
};
inline constexpr Bounds kWestBoostBlock{{-768.0f, -96.0f, 0.0f}, {-640.0f, 96.0f, 96.0f}};
inline constexpr Bounds kEastBoostBlock{{640.0f, -96.0f, 0.0f}, {768.0f, 96.0f, 96.0f}};
inline constexpr Bounds kSouthShelf{{-192.0f, -1088.0f, 176.0f}, {192.0f, -896.0f, 192.0f}};
inline constexpr Bounds kNorthShelf{{-192.0f, 896.0f, 304.0f}, {192.0f, 1280.0f, 320.0f}};

inline std::string text(glm::vec3 v) { return "(" + movement::vec(v) + ")"; }

inline bool isNear(float value, float target, float tolerance) {
    return std::abs(value - target) <= tolerance;
}

// A loop over thousands of nodes or links counts its failures here and keeps the first one, so a
// broken graph gives one line and not ten thousand.
struct Faults {
    int count = 0;
    std::string first;

    void add(const std::string &what) {
        if (count == 0) {
            first = what;
        }
        ++count;
    }
    std::string report() const { return std::to_string(count) + " faults. The first: " + first; }
};

// --- arena01 -------------------------------------------------------------------------------------

inline const p341::MapData &arena() {
    static const p341::MapData kMap = movement::arenaMap();
    return kMap;
}

// The graph of arena01, built once in a run of the test program and shared by its cases. ctest
// starts the program once for each case, so each case that calls this pays one build.
inline const p341::NavGraph &arenaGraph() {
    static const p341::NavGraph kGraph = p341::buildNavGraph(arena());
    return kGraph;
}

// --- Rooms ---------------------------------------------------------------------------------------

// The six brushes around the free space `mins` to `maxs`, each 16 thick. The top of the floor is
// `mins.z`. A wall that stands 16 past a grid column leaves the player box 1 unit of room.
inline std::string shell(glm::vec3 mins, glm::vec3 maxs) {
    const glm::vec3 t(16.0f);
    const glm::vec3 lo = mins - t;
    const glm::vec3 hi = maxs + t;
    return movement::box({lo.x, lo.y, lo.z}, {hi.x, hi.y, mins.z}, "floor") +
           movement::box({lo.x, lo.y, maxs.z}, {hi.x, hi.y, hi.z}, "sky") +
           movement::box({lo.x, lo.y, mins.z}, {mins.x, hi.y, maxs.z}, "wall") +
           movement::box({maxs.x, lo.y, mins.z}, {hi.x, hi.y, maxs.z}, "wall") +
           movement::box({mins.x, lo.y, mins.z}, {maxs.x, mins.y, maxs.z}, "wall") +
           movement::box({mins.x, maxs.y, mins.z}, {maxs.x, hi.y, maxs.z}, "wall");
}

inline p341::MapData roomMap(glm::vec3 mins, glm::vec3 maxs, std::string_view brushes = "",
                             std::string_view entities = "") {
    return movement::parsed(
        movement::entity("worldspawn", "", shell(mins, maxs) + std::string(brushes)) +
        std::string(entities));
}

// The square room of most fixtures: 7 x 7 grid columns, X and Y from -96 to 96, floor at Z 0.
inline p341::MapData squareRoom(float height, std::string_view brushes = "") {
    return roomMap({-112.0f, -112.0f, 0.0f}, {112.0f, 112.0f, height}, brushes);
}

// The square room with a pillar 16 x 16 on the column (0, 0). The pillar takes that one position.
// A player box that goes from (-32, 0) to (0, 32) cuts the corner of the pillar, and the line
// between the two positions does not.
inline p341::MapData pillarRoom() {
    return squareRoom(128.0f, movement::box({-8.0f, -8.0f, 0.0f}, {8.0f, 8.0f, 128.0f}));
}

// The square room with a block of height `height` from X 16 to the east wall. The node (0, 0)
// stands on the floor and the node (32, 0) on the block, 1 unit from its edge.
inline p341::MapData stepRoom(float height) {
    return squareRoom(512.0f,
                      movement::box({16.0f, -112.0f, 0.0f}, {112.0f, 112.0f, height}, "trim"));
}

// A corridor of one row of 10 nodes: X 0 to 288, Y 0.
inline p341::MapData corridor() { return roomMap({-16.0f, -16.0f, 0.0f}, {304.0f, 16.0f, 128.0f}); }

// A room with a link of each kind: 15 x 7 columns, X -96 to 352. A block 40 high covers the columns
// X -96 and -64, so the columns X -64 and -32 are joined by a jump and a drop. A jump pad lies
// under the column (0, 0) only and throws the player toward +X, where it comes to rest on the
// floor.
inline p341::MapData kindsRoom() {
    return roomMap(
        {-112.0f, -112.0f, 0.0f}, {368.0f, 112.0f, 256.0f},
        movement::box({-112.0f, -112.0f, 0.0f}, {-48.0f, 112.0f, 40.0f}, "trim"),
        movement::jumpPad({-16.0f, -16.0f, 0.0f}, {16.0f, 16.0f, 8.0f}, {96.0f, 0.0f, 88.0f}));
}

// --- Nodes ---------------------------------------------------------------------------------------

inline int nodeCount(const p341::NavGraph &graph) { return static_cast<int>(graph.nodes.size()); }

inline bool isNode(const p341::NavGraph &graph, int node) {
    return node >= 0 && node < nodeCount(graph);
}

inline glm::vec3 originOf(const p341::NavGraph &graph, int node) {
    return graph.nodes[static_cast<std::size_t>(node)].origin;
}

inline glm::vec3 eyeOf(const p341::NavGraph &graph, int node) {
    return originOf(graph, node) + glm::vec3(0.0f, 0.0f, p341::kEyeHeight);
}

// A player that stands on a floor of height `floorZ` has its origin 24 above it (PLAN 5).
inline bool restsOn(float originZ, float floorZ) {
    const float rest = floorZ - p341::kPlayerMins.z;
    return originZ >= rest && originZ <= rest + kRestHeight;
}

// The node of the column (x, y) that stands on a floor of height `floorZ`, or -1.
inline int nodeAt(const p341::NavGraph &graph, float x, float y, float floorZ) {
    for (int node = 0; node < nodeCount(graph); ++node) {
        const glm::vec3 origin = originOf(graph, node);
        if (origin.x == x && origin.y == y && restsOn(origin.z, floorZ)) {
            return node;
        }
    }
    return -1;
}

// The node rule of plan.md for one position: the standing player box is inside the bounds of the
// map and not in a brush, and a trace of it 0.25 units down stops on a walkable plane.
inline bool isStanding(const p341::MapData &map, glm::vec3 position) {
    const bool inside = glm::all(glm::greaterThanEqual(position + p341::kPlayerMins, map.mins)) &&
                        glm::all(glm::lessThanEqual(position + p341::kPlayerMaxs, map.maxs));
    if (!inside) {
        return false;
    }
    if (p341::traceBox(map, position, position, p341::kPlayerMins, p341::kPlayerMaxs).startSolid) {
        return false;
    }
    const p341::Trace down =
        p341::traceBox(map, position, position - glm::vec3(0.0f, 0.0f, kRestHeight),
                       p341::kPlayerMins, p341::kPlayerMaxs);
    return down.fraction < 1.0f && down.normal.z >= p341::MoveTuning{}.minWalkNormalZ;
}

// The node rules of plan.md for every node: on the grid, a standing position, and in the order X,
// then Y, then Z with no node twice.
inline void checkNodeRules(const p341::MapData &map, const p341::NavGraph &graph) {
    Faults faults;
    for (int node = 0; node < nodeCount(graph); ++node) {
        const glm::vec3 origin = originOf(graph, node);
        const std::string name = "node " + std::to_string(node) + " at " + text(origin);
        if (std::fmod(origin.x, p341::kNavCellSize) != 0.0f ||
            std::fmod(origin.y, p341::kNavCellSize) != 0.0f) {
            faults.add(name + " is not on the grid");
        }
        if (!isStanding(map, origin)) {
            faults.add(name + " is not a standing position");
        }
        if (node > 0) {
            const glm::vec3 last = originOf(graph, node - 1);
            const bool rising = last.x != origin.x
                                    ? last.x < origin.x
                                    : (last.y != origin.y ? last.y < origin.y : last.z < origin.z);
            if (!rising) {
                faults.add(name + " is not after node " + std::to_string(node - 1));
            }
        }
    }
    CHECK_MESSAGE(faults.count == 0, faults.report());
}

// The index of the brush with exactly these bounds, or -1.
inline int brushWith(const p341::MapData &map, Bounds bounds) {
    for (std::size_t i = 0; i < map.brushes.size(); ++i) {
        if (map.brushes[i].mins == bounds.mins && map.brushes[i].maxs == bounds.maxs) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// The nodes that stand on the brush: the player box of the node, moved 0.25 units down, stops on
// it.
inline std::vector<int> nodesOn(const p341::MapData &map, const p341::NavGraph &graph, int brush) {
    std::vector<int> result;
    for (int node = 0; node < nodeCount(graph); ++node) {
        const glm::vec3 origin = originOf(graph, node);
        const p341::Trace down =
            p341::traceBox(map, origin, origin - glm::vec3(0.0f, 0.0f, kRestHeight),
                           p341::kPlayerMins, p341::kPlayerMaxs);
        if (down.fraction < 1.0f && down.brush == brush) {
            result.push_back(node);
        }
    }
    return result;
}

// The nodes whose player box overlaps the volume.
inline std::vector<int> nodesIn(const p341::NavGraph &graph, const p341::Brush &volume) {
    std::vector<int> result;
    for (int node = 0; node < nodeCount(graph); ++node) {
        if (p341::boxOverlapsBrush(volume, originOf(graph, node), p341::kPlayerMins,
                                   p341::kPlayerMaxs)) {
            result.push_back(node);
        }
    }
    return result;
}

inline std::vector<int> zoneNodes(const p341::MapData &map, const p341::NavGraph &graph) {
    REQUIRE(map.zone.has_value());
    return nodesIn(graph, *map.zone);
}

inline bool contains(const std::vector<int> &nodes, int node) {
    return std::find(nodes.begin(), nodes.end(), node) != nodes.end();
}

// The node of a spawn point: the nearest node, and it stands within 1 unit of the spawn origin.
inline int spawnNode(const p341::NavGraph &graph, const p341::SpawnPoint &spawn) {
    const int node = p341::nearestNavNode(graph, spawn.origin);
    INFO("spawn point at " << text(spawn.origin) << ", node " << node);
    REQUIRE(isNode(graph, node));
    REQUIRE(glm::distance(originOf(graph, node), spawn.origin) <= kSpawnNodeDistance);
    return node;
}

// The node of the spawn point with the spawn index `index` on `side` (PLAN 7: its position among
// the spawn points of its side, in file order).
inline int spawnNode(const p341::MapData &map, const p341::NavGraph &graph, int side, int index) {
    int seen = 0;
    for (const p341::SpawnPoint &spawn : map.spawns) {
        if (spawn.side == side && seen++ == index) {
            return spawnNode(graph, spawn);
        }
    }
    FAIL("side " << side << " has no spawn index " << index);
    return -1;
}

// The node of a lane point: the nearest node, and it stands on the floor of the lane point.
inline int laneNode(const p341::MapData &map, const p341::NavGraph &graph, std::size_t lane) {
    REQUIRE(lane < map.lanePoints.size());
    const glm::vec3 point = map.lanePoints[lane];
    const int node = p341::nearestNavNode(graph, point);
    INFO("lane point at " << text(point) << ", node " << node);
    REQUIRE(isNode(graph, node));
    const glm::vec3 origin = originOf(graph, node);
    REQUIRE(origin.x == point.x);
    REQUIRE(origin.y == point.y);
    REQUIRE(restsOn(origin.z, point.z));
    return node;
}

// --- Links ---------------------------------------------------------------------------------------

inline const p341::NavLink *linkBetween(const p341::NavGraph &graph, int from, int to) {
    for (const p341::NavLink &link : p341::navLinks(graph, from)) {
        if (link.to == to) {
            return &link;
        }
    }
    return nullptr;
}

inline const char *kindName(p341::NavLinkKind kind) {
    switch (kind) {
    case p341::NavLinkKind::Walk:
        return "walk";
    case p341::NavLinkKind::Jump:
        return "jump";
    case p341::NavLinkKind::Drop:
        return "drop";
    case p341::NavLinkKind::JumpPad:
        return "jump pad";
    }
    return "unknown";
}

// The kind of the link from `from` to `to`, or "none".
inline std::string kindBetween(const p341::NavGraph &graph, int from, int to) {
    const p341::NavLink *link = linkBetween(graph, from, to);
    return link == nullptr ? "none" : kindName(link->kind);
}

// The kind that plan.md gives to a walk, jump or drop link with this height difference, or "none".
inline std::string kindForRise(float dz) {
    const float step = p341::MoveTuning{}.stepHeight;
    if (dz >= -step && dz <= step) {
        return "walk";
    }
    if (dz > step && dz <= p341::kNavJumpHeight) {
        return "jump";
    }
    if (dz < -step && dz >= -p341::kNavDropHeight) {
        return "drop";
    }
    return "none";
}

inline bool isFreeBoxMove(const p341::MapData &map, glm::vec3 from, glm::vec3 to) {
    return p341::traceBox(map, from, to, p341::kPlayerMins, p341::kPlayerMaxs).fraction == 1.0f;
}

// The link check of plan.md, with the standing player box and not with a ray: straight up to the
// higher of the two heights, across, and down.
inline bool isFreeLink(const p341::MapData &map, glm::vec3 from, glm::vec3 to) {
    const float top = std::max(from.z, to.z);
    const glm::vec3 above(from.x, from.y, top);
    const glm::vec3 over(to.x, to.y, top);
    return isFreeBoxMove(map, from, above) && isFreeBoxMove(map, above, over) &&
           isFreeBoxMove(map, over, to);
}

// A ray from `eye` reaches `target`.
inline bool sees(const p341::MapData &map, glm::vec3 eye, glm::vec3 target) {
    return p341::traceBox(map, eye, target, kRay, kRay).fraction == 1.0f;
}

// --- Search --------------------------------------------------------------------------------------

// The smallest cost in seconds from `from` to every node, by a search of the test over navLinks.
// With `jumpPads` false it does not follow a jump pad link. A node with no path has
// kNavUnreachable.
inline std::vector<float> searchTimes(const p341::NavGraph &graph, int from, bool jumpPads = true) {
    std::vector<float> times(graph.nodes.size(), p341::kNavUnreachable);
    REQUIRE(isNode(graph, from));
    using Entry = std::pair<float, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
    times[static_cast<std::size_t>(from)] = 0.0f;
    open.emplace(0.0f, from);
    while (!open.empty()) {
        const auto [seconds, node] = open.top();
        open.pop();
        if (seconds > times[static_cast<std::size_t>(node)]) {
            continue;
        }
        for (const p341::NavLink &link : p341::navLinks(graph, node)) {
            if (!isNode(graph, link.to) || (!jumpPads && link.kind == p341::NavLinkKind::JumpPad)) {
                continue;
            }
            const float next = seconds + link.seconds;
            if (next < times[static_cast<std::size_t>(link.to)]) {
                times[static_cast<std::size_t>(link.to)] = next;
                open.emplace(next, link.to);
            }
        }
    }
    return times;
}

// The findNavPath rules of plan.md for a path that must exist: it is not empty, it starts with
// `from` and ends with `to`, each step is a link, `seconds` is the sum of the link costs and
// `length` is the sum of the distances between the node origins.
inline void checkPath(const p341::NavGraph &graph, const p341::NavPath &path, int from, int to) {
    INFO("path from node " << from << " to node " << to << ", " << path.nodes.size() << " nodes");
    REQUIRE_FALSE(path.nodes.empty());
    CHECK(path.nodes.front() == from);
    CHECK(path.nodes.back() == to);
    float seconds = 0.0f;
    float length = 0.0f;
    for (std::size_t step = 0; step < path.nodes.size(); ++step) {
        REQUIRE(isNode(graph, path.nodes[step]));
        if (step == 0) {
            continue;
        }
        const p341::NavLink *link = linkBetween(graph, path.nodes[step - 1], path.nodes[step]);
        INFO("step " << step << ": node " << path.nodes[step - 1] << " to node "
                     << path.nodes[step]);
        REQUIRE(link != nullptr);
        seconds += link->seconds;
        length +=
            glm::distance(originOf(graph, path.nodes[step - 1]), originOf(graph, path.nodes[step]));
    }
    INFO("seconds " << path.seconds << ", sum of the links " << seconds);
    INFO("length " << path.length << ", sum of the distances " << length);
    CHECK(isNear(path.seconds, seconds, kTimeTolerance));
    CHECK(isNear(path.length, length, kLengthTolerance));
}

// The zone node with the smallest travel time in `times`: "the zone" as a path target (plan.md,
// choice 4).
inline int nearestZoneNode(const p341::MapData &map, const p341::NavGraph &graph,
                           const std::vector<float> &times) {
    REQUIRE(times.size() == graph.nodes.size());
    const std::vector<int> zone = zoneNodes(map, graph);
    REQUIRE_FALSE(zone.empty());
    int best = zone.front();
    for (const int node : zone) {
        if (times[static_cast<std::size_t>(node)] < times[static_cast<std::size_t>(best)]) {
            best = node;
        }
    }
    REQUIRE(times[static_cast<std::size_t>(best)] != p341::kNavUnreachable);
    return best;
}

// The checked path from `from` to the zone.
inline p341::NavPath zonePath(const p341::MapData &map, const p341::NavGraph &graph, int from) {
    const int target = nearestZoneNode(map, graph, p341::navTravelTimes(graph, from));
    p341::NavPath path = p341::findNavPath(graph, from, target);
    checkPath(graph, path, from, target);
    return path;
}

// The checked path from `from` to `to`.
inline p341::NavPath pathBetween(const p341::NavGraph &graph, int from, int to) {
    p341::NavPath path = p341::findNavPath(graph, from, to);
    checkPath(graph, path, from, to);
    return path;
}

// The first difference of two graphs, or an empty text when every node and link is equal.
inline std::string difference(const p341::NavGraph &a, const p341::NavGraph &b) {
    if (a.nodes.size() != b.nodes.size() || a.links.size() != b.links.size()) {
        return std::to_string(a.nodes.size()) + " nodes and " + std::to_string(a.links.size()) +
               " links, against " + std::to_string(b.nodes.size()) + " and " +
               std::to_string(b.links.size());
    }
    for (std::size_t i = 0; i < a.nodes.size(); ++i) {
        if (a.nodes[i].origin != b.nodes[i].origin ||
            a.nodes[i].firstLink != b.nodes[i].firstLink ||
            a.nodes[i].linkCount != b.nodes[i].linkCount) {
            return "node " + std::to_string(i);
        }
    }
    for (std::size_t i = 0; i < a.links.size(); ++i) {
        if (a.links[i].to != b.links[i].to || a.links[i].seconds != b.links[i].seconds ||
            a.links[i].kind != b.links[i].kind) {
            return "link " + std::to_string(i);
        }
    }
    return "";
}

} // namespace nav
