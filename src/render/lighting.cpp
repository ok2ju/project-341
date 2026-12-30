#include "render/lighting.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cstddef>
#include <limits>

namespace p341 {

RenderPasses renderPasses(Quality quality) { return {.shadow = quality == Quality::High}; }

bool castsShadow(Material material) { return material != Material::Zone; }

glm::mat4 sunShadowMatrix(glm::vec3 mins, glm::vec3 maxs) {
    mins -= kShadowMargin;
    maxs += kShadowMargin;
    // The eye looks from the sun to the origin of the map. Its place along that line has no effect
    // on an orthographic projection.
    const glm::mat4 view =
        glm::lookAt(glm::normalize(kSunDirection), glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, 1.0f));
    // The bounds of the grown box as the eye sees it.
    glm::vec3 low(std::numeric_limits<float>::infinity());
    glm::vec3 high(-std::numeric_limits<float>::infinity());
    for (const float x : {mins.x, maxs.x}) {
        for (const float y : {mins.y, maxs.y}) {
            for (const float z : {mins.z, maxs.z}) {
                const glm::vec3 corner(view * glm::vec4(x, y, z, 1.0f));
                low = glm::min(low, corner);
                high = glm::max(high, corner);
            }
        }
    }
    // The eye looks along its -Z axis, so the point nearest to the sun has the largest z.
    return glm::ortho(low.x, high.x, low.y, high.y, -high.z, -low.z) * view;
}

LightUniforms lightUniforms(std::span<const PointLight> lights) {
    LightUniforms uniforms;
    const std::size_t count = std::min<std::size_t>(lights.size(), kMaxLights);
    uniforms.count = static_cast<int>(count);
    for (std::size_t index = 0; index < count; ++index) {
        uniforms.positionRadius[index] = glm::vec4(lights[index].origin, lights[index].radius);
        uniforms.color[index] = lights[index].color;
    }
    return uniforms;
}

} // namespace p341
