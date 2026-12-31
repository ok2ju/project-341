#include "render/material.h"

#include <array>
#include <cstddef>
#include <iterator>

namespace p341 {

namespace {

using Rgb = std::array<uint8_t, 3>;

// The drawn materials in the order of `Material`, then `sky`. The colours stay away from the blue
// and the orange of the teams.
constexpr MaterialRow kMaterials[] = {
    {
        .name = "floor",
        .textureSet = "Concrete016",
        .repeatUnits = kTextureRepeatUnits,
        .base = {104, 106, 110},
        .line = {76, 78, 82},
    },
    {
        .name = "wall",
        .textureSet = "MetalPlates009",
        .repeatUnits = kTextureRepeatUnits,
        .base = {164, 162, 156},
        .line = {130, 128, 122},
    },
    {
        .name = "trim",
        .textureSet = "MetalPlates004",
        .repeatUnits = kTextureRepeatUnits,
        .base = {92, 84, 100},
        .line = {128, 118, 138},
    },
    {
        .name = "pad",
        .textureSet = "",
        .repeatUnits = kGridRepeatUnits,
        .base = {70, 170, 96},
        .line = {190, 240, 200},
    },
    {
        .name = "zone",
        .textureSet = "",
        .repeatUnits = kGridRepeatUnits,
        .base = {226, 204, 84},
        .line = {255, 244, 180},
    },
    {.name = "sky", .textureSet = "", .repeatUnits = kGridRepeatUnits, .base = {}, .line = {}},
};
static_assert(std::size(kMaterials) == kMaterialCount + 1);

constexpr uint8_t kOpaque = 255;
constexpr std::size_t kTexelBytes = 4;

} // namespace

std::span<const MaterialRow> materialRows() { return kMaterials; }

const MaterialRow &materialRow(Material material) {
    return kMaterials[static_cast<std::size_t>(material)];
}

std::optional<Material> materialOf(std::string_view name) {
    for (std::size_t index = 0; index < std::size(kMaterials); ++index) {
        if (kMaterials[index].name == name) {
            // The last row is `sky`, which is no `Material`.
            return index < kMaterialCount ? std::optional(static_cast<Material>(index))
                                          : std::nullopt;
        }
    }
    return Material::Wall;
}

std::vector<uint8_t> gridTexture(Material material) {
    const MaterialRow &row = materialRow(material);
    std::vector<uint8_t> pixels;
    pixels.reserve(kTexelBytes * kGridTextureSize * kGridTextureSize);
    for (int y = 0; y < kGridTextureSize; ++y) {
        for (int x = 0; x < kGridTextureSize; ++x) {
            const Rgb &color = (x == 0 || y == 0) ? row.line : row.base;
            pixels.insert(pixels.end(), color.begin(), color.end());
            pixels.push_back(kOpaque);
        }
    }
    return pixels;
}

} // namespace p341
