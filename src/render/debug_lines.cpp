#include "render/debug_lines.h"

namespace p341 {

void addBoxLines(std::vector<DebugLine> &lines, glm::vec3 mins, glm::vec3 maxs, glm::vec3 color) {
    constexpr unsigned kCorners = 8;
    constexpr unsigned kAxes = 3;
    // Bit `axis` of a corner is set when the corner is at `maxs` on that axis.
    const auto cornerAt = [&](unsigned corner) {
        return glm::vec3((corner & 1U) != 0 ? maxs.x : mins.x, (corner & 2U) != 0 ? maxs.y : mins.y,
                         (corner & 4U) != 0 ? maxs.z : mins.z);
    };
    for (unsigned corner = 0; corner < kCorners; ++corner) {
        for (unsigned axis = 0; axis < kAxes; ++axis) {
            const unsigned bit = 1U << axis;
            if ((corner & bit) == 0) {
                lines.push_back(
                    {.from = cornerAt(corner), .to = cornerAt(corner | bit), .color = color});
            }
        }
    }
}

} // namespace p341
