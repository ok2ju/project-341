#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace p341 {

// RGBA8, row by row, the top row of the picture first.
struct Image {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> pixels;
};

struct ImageResult {
    bool ok = false;
    std::string message; // empty when ok
    Image image;         // empty when not ok
};

// Reads a PNG or a JPEG file. `path` is UTF-8. A message names the path.
ImageResult loadImage(std::string_view path);

// Decodes the bytes of a PNG or a JPEG file. A message holds `name`.
ImageResult decodeImage(std::span<const uint8_t> bytes, std::string_view name);

// Turns the order of the rows around. OpenGL takes the bottom row first.
void flipRows(Image &image);

} // namespace p341
