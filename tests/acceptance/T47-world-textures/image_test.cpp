#include <doctest/doctest.h>

#include "render/file.h"
#include "render/image.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;

namespace {

// The image files beside this test:
// - rgba.png: 5 x 3, RGBA. `rgbaTexel` gives each texel.
// - grey.png: 3 x 2, one channel. `kGreys` gives each texel.
// - blocks.jpg: 32 x 16, four blocks of 16 x 8, each of one colour.
// - cut_off.png: the first bytes of rgba.png, up to the middle of its pixel data.
// - text.png: a line of text. empty.png: no byte.
const std::string kDir = P341_SUPPORT_MAP_DIR "/../../acceptance/T47-world-textures/";

using Texel = std::array<int, 4>;

// Row 0 is the top row of the picture. No two texels are equal.
Texel rgbaTexel(int x, int y) {
    return {10 + (40 * x), 20 + (80 * y), 200 - (30 * x) - (10 * y), 255 - (10 * x) - (50 * y)};
}

constexpr int kGreys[2][3] = {{0, 80, 160}, {200, 128, 255}};

// JPEG loses detail. The blocks are far more than this apart.
constexpr int kJpegTolerance = 4;

Texel texelAt(const Image &image, int x, int y) {
    const std::size_t first = static_cast<std::size_t>((y * image.width) + x) * 4;
    return {image.pixels[first], image.pixels[first + 1], image.pixels[first + 2],
            image.pixels[first + 3]};
}

void checkSize(const Image &image, int width, int height) {
    REQUIRE(image.width == width);
    REQUIRE(image.height == height);
    REQUIRE(image.pixels.size() == static_cast<std::size_t>(width * height * 4));
}

Image goodImage(std::string_view file) {
    ImageResult result = loadImage(kDir + std::string(file));
    INFO(result.message);
    REQUIRE(result.ok);
    CHECK(result.message.empty());
    return result.image;
}

std::vector<std::uint8_t> bytesOf(std::string_view file) {
    const std::optional<std::string> content = readFile(kDir + std::string(file));
    REQUIRE(content.has_value());
    return {content->begin(), content->end()};
}

// An error with a message that holds `name`, and no part of an image.
void checkRefused(const ImageResult &result, std::string_view name) {
    CHECK_FALSE(result.ok);
    CAPTURE(result.message);
    CHECK(result.message.find(name) != std::string::npos);
    CHECK(result.image.width == 0);
    CHECK(result.image.height == 0);
    CHECK(result.image.pixels.empty());
}

} // namespace

// Criterion A1, and the worry "the row order of a decoded image".
TEST_CASE("image: a PNG gives its exact RGBA texels with the top row first") {
    const Image image = goodImage("rgba.png");

    checkSize(image, 5, 3);
    for (int y = 0; y < 3; ++y) {
        for (int x = 0; x < 5; ++x) {
            CAPTURE(x);
            CAPTURE(y);
            CHECK(texelAt(image, x, y) == rgbaTexel(x, y));
        }
    }
}

// Criterion A1.
TEST_CASE("image: a JPEG gives its four corner colours with the top row first") {
    const Image image = goodImage("blocks.jpg");

    checkSize(image, 32, 16);
    struct Row {
        std::string_view corner;
        int x;
        int y;
        Texel color;
    };
    const Row blocks[] = {
        {"top left", 0, 0, {200, 40, 40, 255}},
        {"top right", 31, 0, {40, 180, 60, 255}},
        {"bottom left", 0, 15, {50, 70, 200, 255}},
        {"bottom right", 31, 15, {220, 210, 60, 255}},
    };
    for (const Row &row : blocks) {
        CAPTURE(row.corner);
        const Texel texel = texelAt(image, row.x, row.y);
        for (std::size_t channel = 0; channel < 3; ++channel) {
            CAPTURE(channel);
            CAPTURE(texel[channel]);
            CHECK(std::abs(texel[channel] - row.color[channel]) <= kJpegTolerance);
        }
        CHECK(texel[3] == 255);
    }
}

// Criterion R1, and the worry "a grey image that is read as red only".
TEST_CASE("image: a PNG with one channel gives the grey in red and green and blue") {
    const Image image = goodImage("grey.png");

    checkSize(image, 3, 2);
    for (int y = 0; y < 2; ++y) {
        for (int x = 0; x < 3; ++x) {
            CAPTURE(x);
            CAPTURE(y);
            const int grey = kGreys[y][x];
            CHECK(texelAt(image, x, y) == Texel{grey, grey, grey, 255});
        }
    }
}

// Criterion A1, and the worry "a broken image file that passes as a good one".
TEST_CASE("image: a missing file and a broken file give an error with the path and no image") {
    for (const std::string_view file : {"missing.png", "text.png", "cut_off.png", "empty.png"}) {
        CAPTURE(file);
        // Each file but the first one is there, so the refusal is about its content.
        CHECK(readFile(kDir + std::string(file)).has_value() == (file != "missing.png"));
        const std::string path = kDir + std::string(file);
        checkRefused(loadImage(path), path);
    }
}

// Criterion R1 (PLAN 2: also the images inside a model file).
TEST_CASE("image: the bytes of a file decode to the same image as the file") {
    for (const std::string_view file : {"rgba.png", "grey.png", "blocks.jpg"}) {
        CAPTURE(file);
        const Image fromFile = goodImage(file);
        const std::vector<std::uint8_t> bytes = bytesOf(file);

        const ImageResult result = decodeImage(bytes, "image 7 of body.glb");

        INFO(result.message);
        REQUIRE(result.ok);
        CHECK(result.message.empty());
        checkSize(result.image, fromFile.width, fromFile.height);
        CHECK(result.image.pixels == fromFile.pixels);
    }

    const std::vector<std::uint8_t> broken = bytesOf("cut_off.png");
    checkRefused(decodeImage(broken, "image 7 of body.glb"), "image 7 of body.glb");
    checkRefused(decodeImage(std::span<const std::uint8_t>{}, "image 8 of body.glb"),
                 "image 8 of body.glb");
}

// Criterion R2, and the worry "a texture shows upside down".
TEST_CASE("image: flipRows turns the order of the rows around and keeps each row") {
    for (const int height : {1, 2, 3, 4}) {
        CAPTURE(height);
        const int width = 3;
        Image image{.width = width, .height = height, .pixels = {}};
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                for (int channel = 0; channel < 4; ++channel) {
                    image.pixels.push_back(
                        static_cast<std::uint8_t>((50 * y) + (10 * x) + channel));
                }
            }
        }
        const Image before = image;

        flipRows(image);

        checkSize(image, width, height);
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                CAPTURE(x);
                CAPTURE(y);
                CHECK(texelAt(image, x, y) == texelAt(before, x, height - 1 - y));
            }
        }
    }
}
