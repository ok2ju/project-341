#include <doctest/doctest.h>

#include "render/debug_lines.h"
#include "ui/debug_overlay.h"

#include "scene.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <bit>
#include <set>
#include <utility>
#include <vector>

using namespace p341;

namespace {

// The corner of the box at `point`: bit 0, 1 and 2 are set where X, Y and Z are at `maxs`. -1 when
// `point` is no corner.
int cornerOf(glm::vec3 point, glm::vec3 mins, glm::vec3 maxs) {
    int corner = 0;
    for (int axis = 0; axis < 3; ++axis) {
        if (scene::isNear(point[axis], maxs[axis])) {
            corner |= 1 << axis;
        } else if (!scene::isNear(point[axis], mins[axis])) {
            return -1;
        }
    }
    return corner;
}

} // namespace

// Criterion R11.
TEST_CASE("debug: the speed meter shows the horizontal speed and a box gives its 12 edges") {
    CHECK_NEAR(horizontalSpeed({300.0f, 400.0f, 999.0f}), 500.0f);
    CHECK_NEAR(horizontalSpeed({0.0f, 0.0f, -270.0f}), 0.0f);

    const DebugLine first{
        .from = {1.0f, 2.0f, 3.0f}, .to = {4.0f, 5.0f, 6.0f}, .color = {0.5f, 0.25f, 0.125f}};
    std::vector<DebugLine> lines{first};
    const glm::vec3 mins(10.0f, 20.0f, 30.0f);
    const glm::vec3 maxs(40.0f, 60.0f, 90.0f);
    const glm::vec3 color(1.0f, 0.0f, 0.5f);

    addBoxLines(lines, mins, maxs, color);

    REQUIRE(lines.size() == 13U);
    CHECK_NEAR(lines[0].from, first.from);
    CHECK_NEAR(lines[0].to, first.to);
    CHECK_NEAR(lines[0].color, first.color);

    std::set<std::pair<int, int>> edges;
    for (std::size_t i = 1; i < lines.size(); ++i) {
        CAPTURE(i);
        const int from = cornerOf(lines[i].from, mins, maxs);
        const int to = cornerOf(lines[i].to, mins, maxs);
        REQUIRE(from >= 0);
        REQUIRE(to >= 0);
        // An edge joins two corners that differ on exactly one axis.
        CHECK(std::has_single_bit(static_cast<unsigned>(from ^ to)));
        edges.insert(std::minmax(from, to));
        CHECK_NEAR(lines[i].color, color);
    }
    CHECK(edges.size() == 12U);
}
