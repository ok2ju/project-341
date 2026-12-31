#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace p341 {

// The materials that are drawn (PLAN 7). `sky` is not one of them.
enum class Material : uint8_t { Floor, Wall, Trim, Pad, Zone };
inline constexpr int kMaterialCount = 5;

inline constexpr int kGridTextureSize = 64; // texels per side

inline constexpr float kTextureRepeatUnits = 128.0f; // of a texture set [tune]
inline constexpr float kGridRepeatUnits = 64.0f;     // one cell of the grid

// The three images of a texture set, in assets/textures/<set>/ (PLAN 10).
inline constexpr std::string_view kAlbedoFile = "albedo.png";
inline constexpr std::string_view kNormalFile = "normal.png"; // the OpenGL form: green is up
inline constexpr std::string_view kRoughnessFile = "roughness.png";

struct MaterialRow {
    std::string_view name;         // in the map
    std::string_view textureSet;   // a folder of assets/textures. Empty: the grid texture
    float repeatUnits = 0.0f;      // the world size of one repeat of the texture
    std::array<uint8_t, 3> base{}; // of the grid
    std::array<uint8_t, 3> line{}; // of the grid
};

// One row for each material name of PLAN 7: first the drawn ones in the order of `Material`, then
// `sky`.
std::span<const MaterialRow> materialRows();
const MaterialRow &materialRow(Material material);

// The material of a face by its name in the map. Empty for `sky`, which is not drawn. An unknown
// name gives `Wall`.
std::optional<Material> materialOf(std::string_view name);

// One cell of the grid as RGBA8, row by row: a line along row 0 and column 0, and the base colour
// of the material in the rest.
std::vector<uint8_t> gridTexture(Material material);

} // namespace p341
