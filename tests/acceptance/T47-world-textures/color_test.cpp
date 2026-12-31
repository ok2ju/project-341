#include <doctest/doctest.h>

#include "render/color.h"

#include <glm/glm.hpp>

using namespace p341;

namespace {

constexpr float kTolerance = 0.00001f;

bool isNear(float value, float target) { return glm::abs(value - target) <= kTolerance; }

} // namespace

// Criterion A4. The linear values are those of IEC 61966-2-1: `s / 12.92` up to 0.04045, and
// `((s + 0.055) / 1.055) ^ 2.4` above it.
TEST_CASE("color: sRGB to linear and back follows the table") {
    struct Row {
        float srgb;
        float linear;
    };
    const Row rows[] = {
        {0.0f, 0.0f},      {0.02f, 0.001548f}, {0.04045f, 0.003131f}, {0.25f, 0.050876f},
        {0.5f, 0.214041f}, {0.75f, 0.522522f}, {1.0f, 1.0f},
    };
    for (const Row &row : rows) {
        CAPTURE(row.srgb);
        CAPTURE(row.linear);
        const float linear = srgbToLinear(row.srgb);
        CAPTURE(linear);
        CHECK(isNear(linear, row.linear));
        const float back = linearToSrgb(linear);
        CAPTURE(back);
        CHECK(isNear(back, row.srgb));
    }

    // From the linear value of the table, so that two wrong functions cannot hide each other.
    CHECK(glm::abs(linearToSrgb(0.214041f) - 0.5f) <= 0.0001f);
    CHECK(glm::abs(linearToSrgb(0.001548f) - 0.02f) <= 0.0001f);

    const glm::vec3 color = srgbToLinear(glm::vec3(0.25f, 0.5f, 0.75f));
    CHECK(isNear(color.x, 0.050876f));
    CHECK(isNear(color.y, 0.214041f));
    CHECK(isNear(color.z, 0.522522f));
}
