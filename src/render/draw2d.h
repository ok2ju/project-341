#pragma once

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace p341 {

// Quads and text in the plane of the screen, as data. No function here needs a window or OpenGL:
// Renderer::draw2d draws a list. Positions and sizes are pixels, and Y grows down from the top left
// corner.

struct Rect {
    float x = 0.0f; // of the top left corner
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
};

struct Quad2d {
    Rect rect;
    glm::vec4 color{1.0f};
};

struct Text2d {
    glm::vec2 pos{0.0f}; // the top left corner of the line
    float size = 0.0f;   // the height of the line
    glm::vec4 color{1.0f};
    std::string text; // ASCII 32 to 126. Any other byte is drawn as '?'
};

// The texts are drawn over the quads.
struct DrawList2d {
    std::vector<Quad2d> quads;
    std::vector<Text2d> texts;
};

inline constexpr std::string_view kFontFile = "fonts/JetBrainsMono-Bold.ttf"; // under `assets`

struct FontStart {
    bool ok = false;
    std::string message; // empty when ok
};

// One character at the text size 1. Multiply by the size for pixels.
struct Glyph {
    Rect place; // relative to the top left corner of the line
    Rect uv;    // of the atlas, 0 to 1
    float advance = 0.0f;
};

inline constexpr int kFontAtlasSize = 1024; // the width and the height in texels
inline constexpr int kGlyphCount = 95;      // ASCII 32 to 126

// The font of all texts. The glyphs are in one atlas at one size, and every text size scales them.
class Font {
  public:
    // Reads a .ttf file. `path` is UTF-8.
    FontStart load(std::string_view path);

    // The sum of the widths of the characters. 0 before a load that returned ok.
    float textWidth(std::string_view text, float size) const;

    const Glyph &glyph(char character) const;

    // One byte of coverage per texel, row by row from the top. Empty before a load that returned
    // ok.
    const std::vector<uint8_t> &atlas() const { return atlasPixels; }

    // The middle of a texel with full coverage, for the quads without a glyph.
    static glm::vec2 solidUv();

  private:
    std::array<Glyph, kGlyphCount> glyphs{};
    std::vector<uint8_t> atlasPixels;
};

// The place of a line of text: {pos.x, pos.y, textWidth(text, size), size}.
Rect textRect(const Font &font, const Text2d &text);

} // namespace p341
