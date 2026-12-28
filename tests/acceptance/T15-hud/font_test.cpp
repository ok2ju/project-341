#include <doctest/doctest.h>

#include "huds.h"

#include <cmath>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;
using namespace huds;

namespace {

// Two widths are equal when they differ by less than a thousandth of a pixel per 10 pixels.
bool isSameWidth(float value, float expected) {
    return std::abs(value - expected) <= 1e-4f * std::max(expected, 1.0f);
}

} // namespace

// Criterion R6, the load (PLAN 10 "Font", PLAN 11). The test program opens no window.
TEST_CASE("font: a path with no file is refused and the font of the assets loads with no "
          "window") {
    CHECK(kFontFile.starts_with("fonts/"));
    CHECK(kFontFile.ends_with(".ttf"));

    Font missing;
    const FontStart refused = missing.load(std::string(P341_ASSET_DIR) + "/fonts/no-such-font.ttf");
    CHECK_FALSE(refused.ok);
    CHECK(refused.message != "");
    CHECK(missing.textWidth("A", 32.0f) == 0.0f);

    Font loaded;
    const FontStart start = loaded.load(fontPath());
    CHECK(start.ok);
    CHECK(start.message == "");
    CHECK(loaded.textWidth("A", 32.0f) > 0.0f);
}

// Criterion R6, the width, and the worry "the text width does not scale with the size".
TEST_CASE("font: textWidth grows in step with the size and is the sum of its characters and "
          "textRect is the place of a text") {
    const Font &loaded = font();
    const std::vector<std::string> texts = {"A",
                                            "i",
                                            "W",
                                            "0",
                                            "100",
                                            "1:30",
                                            "24%",
                                            "17 / 90",
                                            "Player 10 > Player 5 (head)",
                                            "TEAM B WINS THE ROUND"};

    CHECK(loaded.textWidth("", 32.0f) == 0.0f);
    for (const std::string &line : texts) {
        CAPTURE(line);
        const float width = loaded.textWidth(line, 16.0f);
        CHECK(width > 0.0f);

        const float twice = loaded.textWidth(line, 32.0f);
        CHECK_MESSAGE(isSameWidth(twice, 2.0f * width), twice << " is not 2 x " << width);
        const float thrice = loaded.textWidth(line, 48.0f);
        CHECK_MESSAGE(isSameWidth(thrice, 3.0f * width), thrice << " is not 3 x " << width);

        float sum = 0.0f;
        for (const char character : line) {
            sum += loaded.textWidth(std::string_view(&character, 1), 16.0f);
        }
        CHECK_MESSAGE(isSameWidth(width, sum), width << " is not the sum " << sum);

        Text2d item;
        item.pos = {37.0f, 59.0f};
        item.size = 48.0f;
        item.text = line;
        const Rect rect = textRect(loaded, item);
        CHECK(rect.x == 37.0f);
        CHECK(rect.y == 59.0f);
        CHECK_MESSAGE(isSameWidth(rect.w, thrice), rect.w << " is not " << thrice);
        CHECK(rect.h == 48.0f);
    }
}
