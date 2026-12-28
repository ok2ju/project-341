#include "app/nav_lines.h"

#include <cstddef>

namespace p341 {

namespace {

glm::vec3 colorOf(NavLinkKind kind) {
    switch (kind) {
    case NavLinkKind::Walk:
        return kNavWalkColor;
    case NavLinkKind::Jump:
        return kNavJumpColor;
    case NavLinkKind::Drop:
        return kNavDropColor;
    case NavLinkKind::JumpPad:
        return kNavJumpPadColor;
    }
    return kNavWalkColor; // every value has a case above
}

} // namespace

std::vector<DebugLine> navLines(const NavGraph &graph) {
    std::vector<DebugLine> lines;
    lines.reserve(graph.links.size());
    for (std::size_t i = 0; i < graph.nodes.size(); ++i) {
        for (const NavLink &link : navLinks(graph, static_cast<int>(i))) {
            lines.push_back({
                .from = graph.nodes[i].origin,
                .to = graph.nodes[static_cast<std::size_t>(link.to)].origin,
                .color = colorOf(link.kind),
            });
        }
    }
    return lines;
}

} // namespace p341
