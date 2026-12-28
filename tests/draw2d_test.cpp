#include <doctest/doctest.h>

#include "render/draw2d.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <string>

using namespace p341;

// The rules of the font that no acceptance test of T15 covers: what Renderer::draw2d reads.

namespace {

std::string assetPath(std::string_view file) {
    return std::string(P341_ASSET_DIR) + "/" + std::string(file);
}

} // namespace

TEST_CASE("font: a file that is not a font is refused") {
    Font font;
    const FontStart start = font.load(assetPath("shaders/quad.vert"));
    CHECK_FALSE(start.ok);
    CHECK(start.message != "");
    CHECK(font.atlas().empty());
}

TEST_CASE("font: every glyph is inside the line and the atlas and an unknown byte is a question "
          "mark") {
    Font font;
    REQUIRE(font.load(assetPath(kFontFile)).ok);
    const Glyph &unknown = font.glyph('?');
    CHECK(&font.glyph('\n') == &unknown);
    CHECK(&font.glyph('\xC3') == &unknown);

    for (char character = '!'; character <= '~'; ++character) {
        CAPTURE(character);
        const Glyph &glyph = font.glyph(character);
        CHECK(glyph.advance > 0.0f);
        CHECK(glyph.place.w > 0.0f);
        CHECK(glyph.place.y >= 0.0f);
        CHECK(glyph.place.y + glyph.place.h <= 1.0f);
        CHECK(glyph.uv.w > 0.0f);
        CHECK(glyph.uv.x + glyph.uv.w < 1.0f);
        CHECK(glyph.uv.y + glyph.uv.h < 1.0f);
    }
}

TEST_CASE("font: solidUv is the middle of a texel with full coverage") {
    Font font;
    REQUIRE(font.load(assetPath(kFontFile)).ok);
    const glm::vec2 texel = Font::solidUv() * static_cast<float>(kFontAtlasSize);
    const auto column = static_cast<std::size_t>(texel.x);
    const auto row = static_cast<std::size_t>(texel.y);
    CHECK(texel.x - static_cast<float>(column) == 0.5f);
    CHECK(texel.y - static_cast<float>(row) == 0.5f);
    CHECK(font.atlas().at((row * kFontAtlasSize) + column) == UINT8_MAX);
}
