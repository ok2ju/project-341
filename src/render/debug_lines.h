#pragma once

#include <glm/glm.hpp>

#include <vector>

namespace p341 {

// A line of the debug view, in world coordinates.
struct DebugLine {
    glm::vec3 from{0.0f};
    glm::vec3 to{0.0f};
    glm::vec3 color{1.0f}; // each part is 0 to 1
};

// Appends the 12 edges of a box.
void addBoxLines(std::vector<DebugLine> &lines, glm::vec3 mins, glm::vec3 maxs, glm::vec3 color);

} // namespace p341
