#include <doctest/doctest.h>

#include "render/image.h"
#include "render/material.h"

#include <algorithm>
#include <string>
#include <string_view>

using namespace p341;

namespace {

constexpr int kTextureSize = 1024; // PLAN 10: each image of a set is 1024 x 1024

std::string pathOf(std::string_view set, std::string_view file) {
    return std::string(P341_ASSET_DIR "/textures/") + std::string(set) + "/" + std::string(file);
}

} // namespace

// Criteria A2 and R3 (PLAN 7 and 10, decision 228).
TEST_CASE("materials: each name has one row and pad and zone and sky have no texture set") {
    for (const std::string_view name : {"floor", "wall", "trim", "pad", "zone", "sky"}) {
        CAPTURE(name);
        CHECK(std::ranges::count(materialRows(), name, &MaterialRow::name) == 1);
    }
    CHECK(materialRows().size() == 6U);

    struct Row {
        Material material;
        std::string_view name;
        bool hasSet;
    };
    const Row rows[] = {
        {Material::Floor, "floor", true}, {Material::Wall, "wall", true},
        {Material::Trim, "trim", true},   {Material::Pad, "pad", false},
        {Material::Zone, "zone", false},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const MaterialRow &found = materialRow(row.material);
        CHECK(found.name == row.name);
        CHECK(found.textureSet.empty() == !row.hasSet);
        CHECK(found.repeatUnits > 0.0f);
        if (!row.hasSet) {
            CHECK(found.repeatUnits == kGridRepeatUnits); // the grid looks as before
        }
    }
    const auto sky = std::ranges::find(materialRows(), std::string_view("sky"), &MaterialRow::name);
    REQUIRE(sky != materialRows().end());
    CHECK(sky->textureSet.empty());
}

// Criterion A2. The files are those of `assets/`.
TEST_CASE("materials: the three images of floor and wall and trim load and are 1024 x 1024") {
    for (const Material material : {Material::Floor, Material::Wall, Material::Trim}) {
        const MaterialRow &row = materialRow(material);
        CAPTURE(row.name);
        CHECK_FALSE(row.textureSet.empty()); // an empty name would name the folder itself
        for (const std::string_view file : {kAlbedoFile, kNormalFile, kRoughnessFile}) {
            const ImageResult result = loadImage(pathOf(row.textureSet, file));
            CAPTURE(file);
            CAPTURE(result.message);
            CHECK(result.ok);
            CHECK(result.image.width == kTextureSize);
            CHECK(result.image.height == kTextureSize);
        }
    }
}
