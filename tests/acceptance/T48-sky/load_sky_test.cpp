#include <doctest/doctest.h>

#include "render/image.h"
#include "render/sky.h"

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>

using namespace p341;

namespace {

// The files beside this test: face.png is 1024 x 1024, small.png 512 x 512, wide.png 2048 x 1024,
// tall.png 1024 x 2048, and text.png is a line of text.
const std::filesystem::path kFixtures = P341_SUPPORT_MAP_DIR "/../../acceptance/T48-sky";

// A new folder with six good images. Each test uses its own `name`, because ctest can run two
// tests at the same time. It lies in the build folder, so debug and release can run together too.
std::filesystem::path goodFolder(const std::string &name) {
    const std::filesystem::path folder = std::filesystem::current_path() / ("p341_T48_" + name);
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    for (const std::string_view file : kSkyFiles) {
        std::filesystem::copy_file(kFixtures / "face.png", folder / file);
    }
    return folder;
}

// An error that names the file, and no part of a sky.
void checkRefused(const std::filesystem::path &folder, std::string_view file) {
    const std::string dir = folder.generic_string();
    const SkyResult result = loadSky(dir);
    CHECK_FALSE(result.ok);
    CAPTURE(result.message);
    CHECK(result.message.find(dir) != std::string::npos);
    CHECK(result.message.find(file) != std::string::npos);
    for (const Image &face : result.faces) {
        CHECK(face.width == 0);
        CHECK(face.height == 0);
        CHECK(face.pixels.empty());
    }
}

} // namespace

// Criterion R2, and the worry "under the wrong name".
TEST_CASE("loadSky: each face of the game is the image of the file with the same index") {
    const std::string dir = P341_ASSET_DIR "/sky";

    const SkyResult result = loadSky(dir);

    INFO(result.message);
    REQUIRE(result.ok);
    CHECK(result.message.empty());
    for (std::size_t index = 0; index < kSkyFiles.size(); ++index) {
        CAPTURE(kSkyFiles[index]);
        const ImageResult file = loadImage(dir + "/" + std::string(kSkyFiles[index]));
        REQUIRE(file.ok);
        CHECK(result.faces[index].width == file.image.width);
        CHECK(result.faces[index].height == file.image.height);
        const bool samePixels = result.faces[index].pixels == file.image.pixels;
        CHECK(samePixels);
    }
}

// Criterion R3, and the worry "a missing or wrongly sized image that passes as a good sky". One
// file is wrong at a time, so a check of the first image only is not enough.
TEST_CASE("loadSky: one missing or broken or wrongly sized image refuses the sky") {
    const std::filesystem::path folder = goodFolder("one_wrong");
    REQUIRE(loadSky(folder.generic_string()).ok);

    for (const std::string_view file : kSkyFiles) {
        CAPTURE(file);
        for (const std::string_view wrong : {"", "small.png", "wide.png", "tall.png", "text.png"}) {
            CAPTURE(wrong); // empty: the file is missing
            std::filesystem::remove(folder / file);
            if (!wrong.empty()) {
                std::filesystem::copy_file(kFixtures / wrong, folder / file);
            }
            checkRefused(folder, file);
        }
        std::filesystem::remove(folder / file);
        std::filesystem::copy_file(kFixtures / "face.png", folder / file);
    }
    std::filesystem::remove_all(folder);
}

// Criterion R3.
TEST_CASE("loadSky: a folder that does not exist is an error with the path of the first image") {
    const std::filesystem::path folder = goodFolder("no_folder");
    std::filesystem::remove_all(folder);

    checkRefused(folder, "px.png");
}
