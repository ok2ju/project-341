#include "render/color.h"

#include <cmath>

namespace p341 {

namespace {

// IEC 61966-2-1: a straight line near black, and a power above it.
constexpr float kSrgbLineEnd = 0.04045f;
constexpr float kLinearLineEnd = 0.0031308f;
constexpr float kLineSlope = 12.92f;
constexpr float kOffset = 0.055f;
constexpr float kScale = 1.055f;
constexpr float kPower = 2.4f;

} // namespace

float srgbToLinear(float value) {
    return value <= kSrgbLineEnd ? value / kLineSlope
                                 : std::pow((value + kOffset) / kScale, kPower);
}

float linearToSrgb(float value) {
    return value <= kLinearLineEnd ? value * kLineSlope
                                   : (kScale * std::pow(value, 1.0f / kPower)) - kOffset;
}

glm::vec3 srgbToLinear(glm::vec3 color) {
    return {srgbToLinear(color.x), srgbToLinear(color.y), srgbToLinear(color.z)};
}

} // namespace p341
