#pragma once

#include <glm/glm.hpp>

namespace p341 {

// One box of a model, as data of a table row (PLAN 10). The simulation does not read it.
struct ModelBox {
    glm::vec3 mins{0.0f};
    glm::vec3 maxs{0.0f};
};

} // namespace p341
