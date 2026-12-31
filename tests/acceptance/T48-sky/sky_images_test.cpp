#include <doctest/doctest.h>

#include "render/image.h"
#include "render/lighting.h"
#include "render/sky.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace p341;

namespace {

constexpr int kSize = 1024; // PLAN 10: each image is 1024 x 1024

// The mean step of a channel over an edge of the cube, of 255. The right images give 1.23, and
// one face that is turned, mirrored or exchanged gives 9.0 or more.
constexpr double kMaxEdgeStep = 4.0;

// The direction table of the plan (the face table of OpenGL in the axes of the world). An image
// looks along `look`. Its columns grow along `right` and its rows, from the top, along `down`.
struct CubeFace {
    std::string_view file;
    glm::dvec3 look;
    glm::dvec3 right;
    glm::dvec3 down;
};
const std::array<CubeFace, 6> kFaces{{
    {"px.png", {1, 0, 0}, {0, 0, -1}, {0, -1, 0}},
    {"nx.png", {-1, 0, 0}, {0, 0, 1}, {0, -1, 0}},
    {"py.png", {0, 1, 0}, {1, 0, 0}, {0, 0, 1}},
    {"ny.png", {0, -1, 0}, {1, 0, 0}, {0, 0, -1}},
    {"pz.png", {0, 0, 1}, {1, 0, 0}, {0, -1, 0}},
    {"nz.png", {0, 0, -1}, {-1, 0, 0}, {0, -1, 0}},
}};

// The middle of a texel on a cube from -1024 to 1024. Each part is a whole number, so the
// comparisons below are exact.
glm::dvec3 pointOf(const CubeFace &face, int column, int row) {
    return (face.look * double{kSize}) +
           (face.right * static_cast<double>((2 * column) + 1 - kSize)) +
           (face.down * static_cast<double>((2 * row) + 1 - kSize));
}

const uint8_t *texelOf(const Image &image, int column, int row) {
    return &image.pixels[static_cast<std::size_t>((row * kSize) + column) * 4];
}

// The texel of `face` at a point of `pointOf`.
const uint8_t *texelAt(const Image &image, const CubeFace &face, glm::dvec3 point) {
    return texelOf(image, (static_cast<int>(glm::dot(point, face.right)) + kSize - 1) / 2,
                   (static_cast<int>(glm::dot(point, face.down)) + kSize - 1) / 2);
}

// The images of the game, in the order of `kFaces`.
std::vector<Image> skyImages() {
    std::vector<Image> images;
    for (const CubeFace &face : kFaces) {
        ImageResult result =
            loadImage(std::string(P341_ASSET_DIR "/sky/") + std::string(face.file));
        INFO(result.message);
        REQUIRE(result.ok);
        CAPTURE(face.file);
        REQUIRE(result.image.width == kSize);
        REQUIRE(result.image.height == kSize);
        images.push_back(std::move(result.image));
    }
    return images;
}

} // namespace

// Criterion A1, and the worry "under the wrong name".
TEST_CASE("sky images: the six files exist and are 1024 x 1024") {
    CHECK(kSkyFaceSize == kSize);
    for (std::size_t index = 0; index < kFaces.size(); ++index) {
        CHECK(kSkyFiles[index] == kFaces[index].file); // the order of the OpenGL cube map
    }
    CHECK(skyImages().size() == kFaces.size());
}

// Criterion A2, and the worry "the sun stands somewhere else than the shadows say". The brightest
// part is each texel that is as bright as the one at the place 0.1 % from the top.
TEST_CASE("sky images: the brightest part lies in the sun direction") {
    const std::vector<Image> images = skyImages();
    std::vector<int> brightness;
    for (const Image &image : images) {
        for (std::size_t first = 0; first < image.pixels.size(); first += 4) {
            brightness.push_back((2126 * image.pixels[first]) + (7152 * image.pixels[first + 1]) +
                                 (722 * image.pixels[first + 2]));
        }
    }
    std::vector<int> sorted = brightness;
    const auto place = sorted.begin() + static_cast<std::ptrdiff_t>(sorted.size() / 1000);
    std::ranges::nth_element(sorted, place, std::greater<>());
    const int limit = *place;

    glm::dvec3 sum(0.0);
    int count = 0;
    std::size_t index = 0;
    for (const CubeFace &face : kFaces) {
        for (int row = 0; row < kSize; ++row) {
            for (int column = 0; column < kSize; ++column) {
                if (brightness[index++] >= limit) {
                    sum += glm::normalize(pointOf(face, column, row));
                    ++count;
                }
            }
        }
    }
    REQUIRE(count > 0);
    const glm::dvec3 mean = sum / static_cast<double>(count);

    // One spot, not a sky of one colour or bright places on all sides, whose mean says nothing.
    CAPTURE(count);
    REQUIRE(glm::length(mean) > 0.9);
    const double cosine = glm::dot(glm::normalize(mean), glm::normalize(glm::dvec3(kSunDirection)));
    const double degrees = glm::degrees(glm::acos(glm::min(cosine, 1.0)));
    CAPTURE(degrees);
    CHECK(degrees <= static_cast<double>(kSkySunMaxDegrees));
}

// Criterion R1, and the worry "a face that is turned, mirrored, upside down or under the wrong
// name, so that a cube edge jumps".
TEST_CASE("sky images: the colours go on over each of the 12 edges of the cube") {
    const std::vector<Image> images = skyImages();
    int edges = 0;
    for (std::size_t from = 0; from < kFaces.size(); ++from) {
        for (std::size_t to = from + 1; to < kFaces.size(); ++to) {
            const CubeFace &a = kFaces[from];
            const CubeFace &b = kFaces[to];
            if (glm::dot(a.look, b.look) != 0.0) {
                continue; // opposite faces
            }
            ++edges;
            int sum = 0;
            int texels = 0;
            for (int row = 0; row < kSize; ++row) {
                // Only the border: the top row, the bottom row and the two ends of the others.
                const int step = row == 0 || row == kSize - 1 ? 1 : kSize - 1;
                for (int column = 0; column < kSize; column += step) {
                    const glm::dvec3 point = pointOf(a, column, row);
                    if (glm::dot(point, b.look) != double{kSize - 1}) {
                        continue; // not in the border beside `b`
                    }
                    // One step over the edge: the nearest texel of `b`.
                    const uint8_t *here = texelOf(images[from], column, row);
                    const uint8_t *there = texelAt(images[to], b, point + b.look - a.look);
                    for (int channel = 0; channel < 3; ++channel) {
                        sum += std::abs(int{here[channel]} - int{there[channel]});
                    }
                    ++texels;
                }
            }
            CAPTURE(a.file);
            CAPTURE(b.file);
            CHECK(texels == kSize);
            CHECK(static_cast<double>(sum) / (3.0 * kSize) <= kMaxEdgeStep);
        }
    }
    CHECK(edges == 12);
}
