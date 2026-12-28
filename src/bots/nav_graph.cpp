#include "bots/nav_graph.h"

#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/move.h"
#include "sim/trace.h"
#include "sim/user_cmd.h"
#include "sim/world_state.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>

namespace p341 {

namespace {

// --- Nodes ---------------------------------------------------------------------------------------

// A node is at most this far over its floor.
constexpr float kFloorDistance = 0.25f;
// The heights of the nodes are rounded to this many steps per unit. A trace stops with a rounding
// error, and two floors that differ by exactly the step height must give a walk link.
constexpr float kHeightSteps = 1024.0f;

Trace traceStanding(const MapData &map, glm::vec3 from, glm::vec3 to) {
    return traceBox(map, from, to, kPlayerMins, kPlayerMaxs);
}

// The greatest height at which the player box at X and Y of `position` is below the brush.
float heightBelow(const Brush &brush, glm::vec3 position) {
    float height = std::numeric_limits<float>::lowest();
    for (const Plane &plane : brush.planes) {
        if (plane.normal.z >= 0.0f) {
            continue;
        }
        // The corner of the box that is furthest behind the plane, relative to the origin.
        const glm::vec3 corner =
            glm::mix(kPlayerMins, kPlayerMaxs, glm::lessThan(plane.normal, glm::vec3(0.0f)));
        const float dist = plane.dist - glm::dot(plane.normal, corner);
        const float side = (plane.normal.x * position.x) + (plane.normal.y * position.y);
        height = std::max(height, (dist - side) / plane.normal.z);
    }
    return height;
}

bool isStanding(const MapData &map, glm::vec3 position) {
    const Trace down =
        traceStanding(map, position, position - glm::vec3(0.0f, 0.0f, kFloorDistance));
    return !down.startSolid && down.fraction < 1.0f && down.normal.z >= MoveTuning{}.minWalkNormalZ;
}

// Appends the nodes of the column at X and Y, from the lowest to the highest. The player box falls
// from the top of the map to the first brush, then from below that brush to the next one.
void addColumn(const MapData &map, float x, float y, std::vector<NavNode> &nodes) {
    const std::size_t first = nodes.size();
    const float bottom = map.mins.z - kPlayerMins.z; // the box stands on the bottom of the map
    glm::vec3 position(x, y, map.maxs.z - kPlayerMaxs.z);
    while (position.z > bottom) {
        const Trace fall = traceStanding(map, position, glm::vec3(x, y, bottom));
        if (fall.brush < 0) {
            break;
        }
        const glm::vec3 rest(x, y, std::round(fall.end.z * kHeightSteps) / kHeightSteps);
        if (isStanding(map, rest)) {
            nodes.push_back({.origin = rest});
        }
        position.z = heightBelow(map.brushes[static_cast<std::size_t>(fall.brush)], position);
    }
    std::reverse(nodes.begin() + static_cast<std::ptrdiff_t>(first), nodes.end());
}

// The columns of the grid in which the player box is inside the bounds of the map, and their nodes.
struct Grid {
    glm::ivec2 first{0};
    glm::ivec2 last{0};
    // Column c holds the nodes columnStart[c] up to, not including, columnStart[c + 1].
    std::vector<int> columnStart;

    bool contains(glm::ivec2 column) const {
        return glm::all(glm::greaterThanEqual(column, first)) &&
               glm::all(glm::lessThanEqual(column, last));
    }
    std::size_t index(glm::ivec2 column) const {
        const glm::ivec2 offset = column - first;
        const int index = (offset.x * (last.y - first.y + 1)) + offset.y;
        return static_cast<std::size_t>(index);
    }
};

// The grid of the map with no nodes yet.
Grid gridOf(const MapData &map) {
    const glm::vec2 low = glm::vec2(map.mins - kPlayerMins) / kNavCellSize;
    const glm::vec2 high = glm::vec2(map.maxs - kPlayerMaxs) / kNavCellSize;
    return {
        .first = glm::ivec2(glm::ceil(low)),
        .last = glm::ivec2(glm::floor(high)),
        .columnStart = {},
    };
}

Grid addNodes(const MapData &map, std::vector<NavNode> &nodes) {
    Grid grid = gridOf(map);
    grid.columnStart.push_back(0);
    for (int x = grid.first.x; x <= grid.last.x; ++x) {
        for (int y = grid.first.y; y <= grid.last.y; ++y) {
            addColumn(map, kNavCellSize * static_cast<float>(x),
                      kNavCellSize * static_cast<float>(y), nodes);
            grid.columnStart.push_back(static_cast<int>(nodes.size()));
        }
    }
    return grid;
}

// --- Links ---------------------------------------------------------------------------------------

constexpr float kHalf = 0.5f;

float horizontalDistance(glm::vec3 from, glm::vec3 to) {
    return glm::distance(glm::vec2(from), glm::vec2(to));
}

// The kind of a link between two neighbours that differ in height by `rise`, or empty when the way
// is too high or too deep.
std::optional<NavLinkKind> kindForRise(float rise) {
    const float step = MoveTuning{}.stepHeight;
    if (std::abs(rise) <= step) {
        return NavLinkKind::Walk;
    }
    if (rise > 0.0f && rise <= kNavJumpHeight) {
        return NavLinkKind::Jump;
    }
    if (rise < 0.0f && rise >= -kNavDropHeight) {
        return NavLinkKind::Drop;
    }
    return std::nullopt;
}

// The estimated time of a walk, jump or drop link. A jump takes at least the time until the player
// is as high as the goal. A drop is the way to the edge and then the fall.
float linkSeconds(NavLinkKind kind, glm::vec3 from, glm::vec3 to) {
    const MoveTuning tuning;
    if (kind == NavLinkKind::Walk) {
        return glm::distance(from, to) / tuning.maxSpeed;
    }
    const float across = horizontalDistance(from, to) / tuning.maxSpeed;
    const float rise = to.z - from.z;
    if (kind == NavLinkKind::Drop) {
        return across + std::sqrt(-rise / (tuning.gravity * kHalf));
    }
    const float speed = tuning.jumpVelocity;
    const float riseSeconds =
        (speed - std::sqrt((speed * speed) - (tuning.gravity * rise / kHalf))) / tuning.gravity;
    return std::max(across, riseSeconds);
}

// The standing player box moves up to the higher of the two positions, across and down.
bool isFreeLink(const MapData &map, glm::vec3 from, glm::vec3 to) {
    const float top = std::max(from.z, to.z);
    const glm::vec3 above(from.x, from.y, top);
    const glm::vec3 over(to.x, to.y, top);
    const auto isFree = [&](glm::vec3 start, glm::vec3 end) {
        return traceStanding(map, start, end).fraction == 1.0f;
    };
    return isFree(from, above) && isFree(above, over) && isFree(over, to);
}

// Appends the walk, jump and drop links of the node at `from` to the nodes of one column.
void addColumnLinks(const MapData &map, const Grid &grid, glm::ivec2 column, glm::vec3 from,
                    NavGraph &graph) {
    const std::size_t index = grid.index(column);
    for (int to = grid.columnStart[index]; to < grid.columnStart[index + 1]; ++to) {
        const glm::vec3 target = graph.nodes[static_cast<std::size_t>(to)].origin;
        const std::optional<NavLinkKind> kind = kindForRise(target.z - from.z);
        if (kind && isFreeLink(map, from, target)) {
            graph.links.push_back(
                {.to = to, .seconds = linkSeconds(*kind, from, target), .kind = *kind});
        }
    }
}

// Appends the links of the node at `from` to its 8 neighbour columns.
void addNeighbourLinks(const MapData &map, const Grid &grid, glm::vec3 from, NavGraph &graph) {
    const glm::ivec2 centre(glm::round(glm::vec2(from) / kNavCellSize));
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            const glm::ivec2 column = centre + glm::ivec2(x, y);
            if (column != centre && grid.contains(column)) {
                addColumnLinks(map, grid, column, from, graph);
            }
        }
    }
}

// --- Jump pads -----------------------------------------------------------------------------------

constexpr int kMaxFlightTicks = 10 * kTickRate; // a player that rests nowhere gets no link

bool isOnJumpPad(const MapData &map, glm::vec3 origin) {
    return std::ranges::any_of(map.pushTriggers, [&](const PushTrigger &trigger) {
        return boxOverlapsBrush(trigger.volume, origin, kPlayerMins, kPlayerMaxs);
    });
}

// Runs the movement code of the game for a player that stands on a jump pad and presses nothing,
// until it is at rest. Appends the link to the node nearest to that place.
void addJumpPadLink(const MapData &map, int from, NavGraph &graph) {
    WorldState state;
    PlayerState &player = state.players.front();
    player.origin = graph.nodes[static_cast<std::size_t>(from)].origin;
    player.active = true;
    player.alive = true;
    EventList events;
    for (int tick = 1; tick <= kMaxFlightTicks; ++tick) {
        events.clear();
        movePlayer(map, MoveTuning{}, UserCmd{}, 0, state, events);
        if (!player.grounded || player.velocity != glm::vec3(0.0f)) {
            continue;
        }
        const int to = nearestNavNode(graph, player.origin);
        if (to != from) {
            graph.links.push_back({
                .to = to,
                .seconds = static_cast<float>(tick) * kTickSeconds,
                .kind = NavLinkKind::JumpPad,
            });
        }
        return;
    }
}

// The search divides a distance by this speed, so no link may be faster.
float fastestSpeed(const NavGraph &graph) {
    float fastest = 0.0f;
    for (const NavNode &node : graph.nodes) {
        for (int i = node.firstLink; i < node.firstLink + node.linkCount; ++i) {
            const NavLink &link = graph.links[static_cast<std::size_t>(i)];
            const glm::vec3 target = graph.nodes[static_cast<std::size_t>(link.to)].origin;
            fastest = std::max(fastest, horizontalDistance(node.origin, target) / link.seconds);
        }
    }
    return fastest;
}

} // namespace

int navColumnCount(const MapData &map) {
    const Grid grid = gridOf(map);
    const glm::ivec2 size = glm::max(grid.last - grid.first + 1, glm::ivec2(0));
    return size.x * size.y; // the loader keeps a map inside 65536 units, so it fits an int
}

NavGraph buildNavGraph(const MapData &map) {
    NavGraph graph;
    const Grid grid = addNodes(map, graph.nodes);
    for (std::size_t i = 0; i < graph.nodes.size(); ++i) {
        NavNode &node = graph.nodes[i];
        node.firstLink = static_cast<int>(graph.links.size());
        if (isOnJumpPad(map, node.origin)) {
            addJumpPadLink(map, static_cast<int>(i), graph);
        } else {
            addNeighbourLinks(map, grid, node.origin, graph);
        }
        node.linkCount = static_cast<int>(graph.links.size()) - node.firstLink;
    }
    graph.fastestLinkSpeed = fastestSpeed(graph);
    return graph;
}

std::span<const NavLink> navLinks(const NavGraph &graph, int node) {
    const NavNode &from = graph.nodes[static_cast<std::size_t>(node)];
    return std::span(graph.links)
        .subspan(static_cast<std::size_t>(from.firstLink),
                 static_cast<std::size_t>(from.linkCount));
}

int nearestNavNode(const NavGraph &graph, glm::vec3 position) {
    return nearestNavNode(graph, position, {});
}

int nearestNavNode(const NavGraph &graph, glm::vec3 position, std::span<const int> avoid) {
    int nearest = -1;
    float smallest = std::numeric_limits<float>::infinity();
    for (std::size_t i = 0; i < graph.nodes.size(); ++i) {
        const glm::vec3 offset = graph.nodes[i].origin - position;
        const float squared = glm::dot(offset, offset);
        const int node = static_cast<int>(i);
        if (squared < smallest && std::ranges::find(avoid, node) == avoid.end()) {
            smallest = squared;
            nearest = node;
        }
    }
    return nearest;
}

} // namespace p341
