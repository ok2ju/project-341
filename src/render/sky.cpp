#include "render/sky.h"

#include <cstddef>
#include <utility>

namespace p341 {

SkyResult loadSky(std::string_view dir) {
    SkyResult sky;
    for (std::size_t index = 0; index < kSkyFiles.size(); ++index) {
        const std::string path = std::string(dir) + "/" + std::string(kSkyFiles[index]);
        ImageResult result = loadImage(path);
        if (!result.ok) {
            return {.ok = false, .message = std::move(result.message), .faces = {}};
        }
        if (result.image.width != kSkyFaceSize || result.image.height != kSkyFaceSize) {
            std::string message = "the sky image is not ";
            message += std::to_string(kSkyFaceSize) + " x " + std::to_string(kSkyFaceSize);
            message += ": " + path;
            return {.ok = false, .message = std::move(message), .faces = {}};
        }
        sky.faces[index] = std::move(result.image);
    }
    sky.ok = true;
    return sky;
}

} // namespace p341
