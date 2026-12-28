#include "render/draw2d.h"

#include "render/file.h"

#include <stb_truetype.h>

#include <optional>
#include <utility>

namespace p341 {

namespace {

constexpr char kFirstCharacter = ' ';
constexpr char kLastCharacter = '~';
static_assert(kLastCharacter - kFirstCharacter + 1 == kGlyphCount);

// The line height of the glyphs in the atlas. The largest text of the HUD is about this high at
// 2560 x 1440, so that text is not blurred.
constexpr float kBakeSize = 96.0f;
// Texels between two glyphs. A small text reads a mipmap, where neighbours come closer.
constexpr int kAtlasPadding = 8;

FontStart fontError(std::string message) { return {.ok = false, .message = std::move(message)}; }

} // namespace

FontStart Font::load(std::string_view path) {
    const std::string name(path);
    const std::optional<std::string> file = readFile(path);
    if (!file) {
        return fontError("the font file does not open: " + name);
    }
    const auto *const data = reinterpret_cast<const unsigned char *>(file->c_str());
    stbtt_fontinfo info;
    // stbtt_InitFont does not check the first bytes, and it stops the program on other data.
    if (file->empty() || stbtt_GetFontOffsetForIndex(data, 0) != 0 ||
        stbtt_InitFont(&info, data, 0) == 0) {
        return fontError("the file is not a font: " + name);
    }

    std::vector<uint8_t> pixels(std::size_t{kFontAtlasSize} * kFontAtlasSize);
    std::array<stbtt_packedchar, kGlyphCount> packed{};
    stbtt_pack_context context;
    if (stbtt_PackBegin(&context, pixels.data(), kFontAtlasSize, kFontAtlasSize, 0, kAtlasPadding,
                        nullptr) == 0) {
        return fontError("no memory for the font atlas");
    }
    const bool fits = stbtt_PackFontRange(&context, data, 0, kBakeSize, kFirstCharacter,
                                          kGlyphCount, packed.data()) != 0;
    stbtt_PackEnd(&context);
    if (!fits) {
        return fontError("the glyphs do not fit into the font atlas: " + name);
    }
    pixels.back() = UINT8_MAX; // solidUv. The padding keeps the last texel free

    int ascent = 0;
    stbtt_GetFontVMetrics(&info, &ascent, nullptr, nullptr);
    const float baseline =
        static_cast<float>(ascent) * stbtt_ScaleForPixelHeight(&info, kBakeSize) / kBakeSize;
    constexpr auto kTexel = 1.0f / static_cast<float>(kFontAtlasSize);
    for (std::size_t index = 0; index < glyphs.size(); ++index) {
        const stbtt_packedchar &from = packed[index];
        glyphs[index] = {
            .place =
                {
                    .x = from.xoff / kBakeSize,
                    .y = baseline + (from.yoff / kBakeSize),
                    .w = (from.xoff2 - from.xoff) / kBakeSize,
                    .h = (from.yoff2 - from.yoff) / kBakeSize,
                },
            .uv =
                {
                    .x = static_cast<float>(from.x0) * kTexel,
                    .y = static_cast<float>(from.y0) * kTexel,
                    .w = static_cast<float>(from.x1 - from.x0) * kTexel,
                    .h = static_cast<float>(from.y1 - from.y0) * kTexel,
                },
            .advance = from.xadvance / kBakeSize,
        };
    }
    atlasPixels = std::move(pixels);
    return {.ok = true, .message = {}};
}

float Font::textWidth(std::string_view text, float size) const {
    float width = 0.0f;
    for (const char character : text) {
        width += glyph(character).advance;
    }
    return width * size;
}

const Glyph &Font::glyph(char character) const {
    const bool isKnown = character >= kFirstCharacter && character <= kLastCharacter;
    return glyphs[static_cast<std::size_t>((isKnown ? character : '?') - kFirstCharacter)];
}

glm::vec2 Font::solidUv() {
    constexpr float kHalfTexel = 0.5f / static_cast<float>(kFontAtlasSize);
    return glm::vec2(1.0f - kHalfTexel);
}

Rect textRect(const Font &font, const Text2d &text) {
    return {
        .x = text.pos.x,
        .y = text.pos.y,
        .w = font.textWidth(text.text, text.size),
        .h = text.size,
    };
}

} // namespace p341
