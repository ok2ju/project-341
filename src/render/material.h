#pragma once

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace p341 {

// The materials that are drawn (PLAN 7). `sky` is not one of them.
enum class Material : uint8_t { Floor, Wall, Trim, Pad, Zone };
inline constexpr int kMaterialCount = 5;

inline constexpr int kGridTextureSize = 64; // texels per side

// The material of a face by its name in the map. Empty for `sky`, which is not drawn. An unknown
// name gives `Wall`.
std::optional<Material> materialOf(std::string_view name);

// One cell of the grid as RGBA8, row by row: a line along row 0 and column 0, and the base colour
// of the material in the rest.
std::vector<uint8_t> gridTexture(Material material);

} // namespace p341
