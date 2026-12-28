#pragma once

#include "bots/nav_graph.h"
#include "render/debug_lines.h"

#include <glm/glm.hpp>

#include <vector>

namespace p341 {

// The navigation graph as lines of the debug view. `bots` and `render` do not know each other
// (ADR 5 rule 3), so `app` turns one into the other.

inline constexpr glm::vec3 kNavWalkColor{0.2f, 0.8f, 0.2f};    // green
inline constexpr glm::vec3 kNavJumpColor{0.2f, 0.6f, 1.0f};    // blue
inline constexpr glm::vec3 kNavDropColor{1.0f, 0.5f, 0.1f};    // orange
inline constexpr glm::vec3 kNavJumpPadColor{1.0f, 0.2f, 1.0f}; // pink

// One line for each link, in the order of `graph.links`, in the colour of its kind.
std::vector<DebugLine> navLines(const NavGraph &graph);

} // namespace p341
