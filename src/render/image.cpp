#include "render/image.h"

#include "render/file.h"

#include <stb_image.h>

#include <algorithm>
#include <climits>
#include <cstddef>
#include <memory>
#include <optional>

namespace p341 {

namespace {

constexpr int kChannels = 4;

ImageResult refused(std::string_view name, std::string_view reason) {
    return {
        .ok = false,
        .message = "the image cannot be read: " + std::string(name) + ": " + std::string(reason),
        .image = {},
    };
}

} // namespace

ImageResult loadImage(std::string_view path) {
    const std::optional<std::string> content = readFile(path);
    if (!content) {
        return {
            .ok = false,
            .message = "the image file does not open: " + std::string(path),
            .image = {},
        };
    }
    const std::vector<uint8_t> bytes(content->begin(), content->end());
    return decodeImage(bytes, path);
}

ImageResult decodeImage(std::span<const uint8_t> bytes, std::string_view name) {
    if (bytes.empty()) {
        return refused(name, "no data");
    }
    if (bytes.size() > static_cast<std::size_t>(INT_MAX)) {
        return refused(name, "too large");
    }
    int width = 0;
    int height = 0;
    int channelsInFile = 0;
    const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
        stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &width, &height,
                              &channelsInFile, kChannels),
        stbi_image_free);
    if (!pixels) {
        return refused(name, stbi_failure_reason());
    }
    const std::size_t size = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) *
                             static_cast<std::size_t>(kChannels);
    return {
        .ok = true,
        .message = {},
        .image =
            {
                .width = width,
                .height = height,
                .pixels = std::vector<uint8_t>(pixels.get(), pixels.get() + size),
            },
    };
}

void flipRows(Image &image) {
    const std::ptrdiff_t rowBytes = std::ptrdiff_t{image.width} * kChannels;
    for (int y = 0; y < image.height / 2; ++y) {
        const auto top = image.pixels.begin() + (y * rowBytes);
        const auto bottom = image.pixels.begin() + ((image.height - 1 - y) * rowBytes);
        std::swap_ranges(top, top + rowBytes, bottom);
    }
}

} // namespace p341
