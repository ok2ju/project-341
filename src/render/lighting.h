#pragma once

#include "map/map.h"
#include "render/material.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <span>

namespace p341 {

// The light of the world (PLAN 10): what depends on the quality, the sun and its shadow map, and
// the point lights. Nothing here needs a window.

enum class Quality : uint8_t { Low, High };

inline constexpr int kShadowMapSize = 2048;   // texels per side (PLAN 10)
inline constexpr float kShadowMargin = 16.0f; // units around the bounds of the map

// PLAN 10: the constants of the sun and of the ambient light. Each colour part is 0 to 1. [tune]
inline constexpr glm::vec3 kSunDirection{0.4f, 0.25f, 0.88f}; // to the sun, not normalized
inline constexpr glm::vec3 kSunColor{0.62f, 0.59f, 0.52f};
inline constexpr glm::vec3 kSkyColor{0.46f, 0.50f, 0.56f};
inline constexpr glm::vec3 kGroundColor{0.26f, 0.25f, 0.24f};

// The passes of one frame that depend on the quality.
struct RenderPasses {
    bool shadow = false; // draw the shadow map of the sun, and use it
};
RenderPasses renderPasses(Quality quality);

// True when the faces of this material are drawn into the shadow map.
bool castsShadow(Material material);

// Leads from a world position to the clip space of the shadow map: x, y and z from -1 to 1 for
// each point of the bounds grown by `kShadowMargin`. A point nearer to the sun has the smaller z.
// `mins` and `maxs` are the bounds of the map.
glm::mat4 sunShadowMatrix(glm::vec3 mins, glm::vec3 maxs);

// The point lights in the form of the uniforms of the world shader.
struct LightUniforms {
    std::array<glm::vec4, kMaxLights> positionRadius{}; // xyz: the origin, w: the radius
    std::array<glm::vec3, kMaxLights> color{};          // each part is 0 to 1
    int count = 0;
};
// The first `kMaxLights` lights in their order. Each other entry is zero.
LightUniforms lightUniforms(std::span<const PointLight> lights);

} // namespace p341
