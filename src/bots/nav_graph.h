#pragma once

#include "map/map.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <limits>
#include <span>
#include <vector>

namespace p341 {

// The navigation graph of a map and its searches (PLAN 9). The graph depends on the map only: it
// ignores players, and it holds no route that needs a skill or a teammate.

inline constexpr float kNavCellSize = 32.0f;     // the distance of two samples of the floor
inline constexpr float kNavJumpHeight = 45.0f;   // the highest rise of a jump link
inline constexpr float kNavDropHeight = 400.0f;  // the longest fall of a drop link
inline constexpr int kMaxNavColumns = 1'048'576; // 2^20. arena01 has about 12,500
inline constexpr float kNavUnreachable = std::numeric_limits<float>::infinity(); // seconds

enum class NavLinkKind : uint8_t { Walk, Jump, Drop, JumpPad };

struct NavLink {
    int to = -1;          // index in NavGraph::nodes
    float seconds = 0.0f; // the cost, above 0
    NavLinkKind kind = NavLinkKind::Walk;
};

struct NavNode {
    glm::vec3 origin{0.0f}; // the origin of a player that stands here
    int firstLink = 0;      // index in NavGraph::links
    int linkCount = 0;
};

struct NavGraph {
    std::vector<NavNode> nodes; // in the order X, then Y, then Z
    std::vector<NavLink> links; // the links of node 0, then of node 1, and so on
    // Horizontal units per second of the fastest link. The search needs it for its estimate.
    float fastestLinkSpeed = 0.0f;
};

// The number of grid columns that `buildNavGraph` samples: those in which the player box is inside
// the bounds of the map.
int navColumnCount(const MapData &map);

// Samples the floor on the grid and links the positions. Call it once, after the map loads. The
// time and the memory grow with the columns, so refuse a map with more than kMaxNavColumns before.
//
// A node is a position on the grid where the standing player box is free and rests on walkable
// ground. One column holds a node for each floor. A walk, jump or drop link joins two neighbour
// columns, when the player box moves up, across and down with nothing in its way. A node on a jump
// pad has one link, to the node where the pad throws a player with no input. It has no other link,
// because a player that touches the pad cannot walk on.
NavGraph buildNavGraph(const MapData &map);

std::span<const NavLink> navLinks(const NavGraph &graph, int node);

// The node with the smallest distance to `position`, the lowest index on a tie, or -1 when the
// graph is empty. It tests every node.
int nearestNavNode(const NavGraph &graph, glm::vec3 position);

// The same, but never a node of `avoid`. -1 when no other node is left.
int nearestNavNode(const NavGraph &graph, glm::vec3 position, std::span<const int> avoid);

struct NavPath {
    std::vector<int> nodes; // from the start to the goal. Empty: no path
    float seconds = 0.0f;   // the sum of the link costs
    float length = 0.0f;    // the sum of the distances between the node origins
};

// The path with the smallest cost, by A*. An index outside the graph gives no path. The path does
// not pass the node `avoid`. An `avoid` of -1, `from`, `to` or an index outside the graph avoids
// nothing.
NavPath findNavPath(const NavGraph &graph, int from, int to, int avoid = -1);

// The same for a path that passes no node of `avoid`.
NavPath findNavPath(const NavGraph &graph, int from, int to, std::span<const int> avoid);

// The smallest cost from `from` to every node, by one search. A node with no path has
// `kNavUnreachable`, and so has every node when `from` is outside the graph.
std::vector<float> navTravelTimes(const NavGraph &graph, int from);

} // namespace p341
