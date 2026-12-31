#pragma once

#include <glm/glm.hpp>

namespace p341 {

// The transfer function of sRGB (IEC 61966-2-1). 0 and 1 stay 0 and 1. The world shader holds the
// same function for the end of its work.
float srgbToLinear(float value);
float linearToSrgb(float value);
glm::vec3 srgbToLinear(glm::vec3 color); // each part

} // namespace p341
