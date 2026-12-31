#pragma once

#include "render/image.h"

#include <array>
#include <string>
#include <string_view>

namespace p341 {

// The images of the sky (PLAN 10). Nothing here needs a window.

inline constexpr int kSkyFaceSize = 1024;         // texels per side (PLAN 10)
inline constexpr float kSkySunMaxDegrees = 10.0f; // from the sun of the sky to kSunDirection [tune]

// The images in assets/sky/, each named by the world axis that it looks along. The order is that
// of the faces of an OpenGL cube map, from GL_TEXTURE_CUBE_MAP_POSITIVE_X on.
//
// Each image holds its face as OpenGL reads it with a direction in the Z-up axes of the world, the
// top row first. So the renderer converts no axis, and a side image looks turned or upside down in
// an image viewer. tools/blender/build_sky.py has the direction of each texel.
inline constexpr std::array<std::string_view, 6> kSkyFiles{
    "px.png", "nx.png", "py.png", "ny.png", "pz.png", "nz.png",
};

struct SkyResult {
    bool ok = false;
    std::string message; // empty when ok
    // In the order of kSkyFiles. Each is empty when not ok.
    std::array<Image, kSkyFiles.size()> faces;
};

// Reads the six images of the folder `dir` (UTF-8) in the order of kSkyFiles. A file that is
// missing, broken or not kSkyFaceSize x kSkyFaceSize is an error. The message names its path.
SkyResult loadSky(std::string_view dir);

} // namespace p341
