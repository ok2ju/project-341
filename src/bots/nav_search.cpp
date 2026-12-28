#include "bots/nav_graph.h"

#include <algorithm>
#include <cstddef>
#include <queue>
#include <span>
#include <tuple>
#include <vector>

namespace p341 {

namespace {

constexpr int kNoGoal = -1; // the search visits every node that it can reach

bool isNode(const NavGraph &graph, int node) {
    return node >= 0 && static_cast<std::size_t>(node) < graph.nodes.size();
}

glm::vec3 originOf(const NavGraph &graph, int node) {
    return graph.nodes[static_cast<std::size_t>(node)].origin;
}

// A node that the search has found and not yet visited.
struct OpenNode {
    float estimate = 0.0f; // of the whole path through this node, in seconds
    float seconds = 0.0f;  // from the start to this node
    int node = -1;

    // The priority queue takes the greatest element first: the smallest estimate, then the node
    // nearest to the goal, then the lowest index. So the path does not depend on the order in which
    // the standard library keeps equal elements.
    bool operator<(const OpenNode &other) const {
        return std::tie(other.estimate, seconds, other.node) <
               std::tie(estimate, other.seconds, node);
    }
};

struct SearchResult {
    std::vector<float> seconds; // per node, the smallest cost found
    std::vector<int> previous;  // per node, the node before it on that path, or -1
};

// Visits the nodes from `from` in the order of their estimate, and stops at `goal`. It follows no
// link to a node of `avoid`, except to the goal. `from` is a node of the graph.
SearchResult search(const NavGraph &graph, int from, int goal, std::span<const int> avoid) {
    SearchResult result{
        .seconds = std::vector<float>(graph.nodes.size(), kNavUnreachable),
        .previous = std::vector<int>(graph.nodes.size(), -1),
    };
    // No link improves a time below zero, so the search never enters these nodes.
    for (const int node : avoid) {
        if (isNode(graph, node) && node != goal) {
            result.seconds[static_cast<std::size_t>(node)] = -1.0f;
        }
    }
    // The time to the goal in a straight line at the speed of the fastest link. It is never more
    // than the real time, so the first visit of the goal has the smallest cost.
    const auto secondsLeft = [&](int node) {
        if (goal == kNoGoal || graph.fastestLinkSpeed <= 0.0f) {
            return 0.0f;
        }
        const glm::vec2 here(originOf(graph, node));
        const glm::vec2 there(originOf(graph, goal));
        return glm::distance(here, there) / graph.fastestLinkSpeed;
    };

    std::priority_queue<OpenNode> open;
    result.seconds[static_cast<std::size_t>(from)] = 0.0f;
    open.push({.estimate = secondsLeft(from), .seconds = 0.0f, .node = from});
    while (!open.empty()) {
        const OpenNode current = open.top();
        open.pop();
        if (current.node == goal) {
            break;
        }
        if (current.seconds > result.seconds[static_cast<std::size_t>(current.node)]) {
            continue; // a shorter way to this node was found later
        }
        for (const NavLink &link : navLinks(graph, current.node)) {
            const float seconds = current.seconds + link.seconds;
            const auto to = static_cast<std::size_t>(link.to);
            if (seconds < result.seconds[to]) {
                result.seconds[to] = seconds;
                result.previous[to] = current.node;
                open.push({
                    .estimate = seconds + secondsLeft(link.to),
                    .seconds = seconds,
                    .node = link.to,
                });
            }
        }
    }
    return result;
}

} // namespace

NavPath findNavPath(const NavGraph &graph, int from, int to, int avoid) {
    return findNavPath(graph, from, to, std::span<const int>(&avoid, 1));
}

NavPath findNavPath(const NavGraph &graph, int from, int to, std::span<const int> avoid) {
    if (!isNode(graph, from) || !isNode(graph, to)) {
        return {};
    }
    const SearchResult result = search(graph, from, to, avoid);
    const float seconds = result.seconds[static_cast<std::size_t>(to)];
    if (seconds == kNavUnreachable) {
        return {};
    }
    NavPath path{.nodes = {to}, .seconds = seconds};
    for (int node = to; node != from;) {
        const int previous = result.previous[static_cast<std::size_t>(node)];
        path.length += glm::distance(originOf(graph, previous), originOf(graph, node));
        path.nodes.push_back(previous);
        node = previous;
    }
    std::ranges::reverse(path.nodes);
    return path;
}

std::vector<float> navTravelTimes(const NavGraph &graph, int from) {
    if (isNode(graph, from)) {
        return search(graph, from, kNoGoal, {}).seconds;
    }
    std::vector<float> unreachable(graph.nodes.size(), kNavUnreachable);
    return unreachable;
}

} // namespace p341
