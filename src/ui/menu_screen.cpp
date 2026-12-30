#include "ui/menu_screen.h"

#include "sim/character.h"
#include "sim/limits.h"

#include <algorithm>
#include <cstddef>
#include <span>
#include <string_view>
#include <utility>

namespace p341 {

namespace {

// Every place below is in the design space of the HUD (`hud.cpp`): 1920 x 1080, scaled to fit the
// view and centred in it. So a row below the scoreboard panel stays below it at every view size.
constexpr float kDesignWidth = 1920.0f;
constexpr float kDesignHeight = 1080.0f;
constexpr float kHalf = 0.5f;

constexpr float kTitleY = 30.0f;
constexpr float kTitleSize = 60.0f;
constexpr float kNoteY = 102.0f;
constexpr float kNoteSize = 28.0f;

// The rows share the room from the top to the bottom, so the longest screen (20 rows) still fits.
constexpr float kRowsTop = 150.0f;
constexpr float kRowsBottom = 1068.0f;
constexpr float kScoreboardRowsTop = 972.0f; // the scoreboard panel of the HUD ends at 960
constexpr float kRowLeft = 560.0f;
constexpr float kRowWidth = 800.0f;
constexpr float kMaxRowPitch = 72.0f;
constexpr float kRowGap = 6.0f;
constexpr float kRowPadding = 16.0f; // left of the label and right of the value
constexpr float kMaxRowTextSize = 36.0f;
constexpr float kRowTextShare = 0.7f; // of the row height

// The draft lists stand left and right of the rows.
constexpr float kListLeftA = 40.0f;
constexpr float kListLeftB = 1400.0f;
constexpr float kListTop = 160.0f;
constexpr float kListHeadSize = 36.0f;
constexpr float kListTextSize = 28.0f;
constexpr float kListPitch = 38.0f;
constexpr float kListIndent = 24.0f;

constexpr glm::vec4 kShadeColor{0.0f, 0.0f, 0.0f, 0.6f};
constexpr glm::vec4 kRowColor{0.10f, 0.11f, 0.14f, 0.85f};
constexpr glm::vec4 kPointedRowColor{0.18f, 0.20f, 0.26f, 0.9f};
constexpr glm::vec4 kSelectedRowColor{0.16f, 0.40f, 0.80f, 0.95f};
constexpr glm::vec4 kTextColor{1.0f};
constexpr glm::vec4 kValueColor{0.80f, 0.86f, 1.0f, 1.0f};
constexpr glm::vec4 kDisabledColor{0.5f, 0.5f, 0.5f, 1.0f};
constexpr glm::vec4 kNoteColor{0.85f, 0.85f, 0.85f, 1.0f};

// Turns places of the design space into pixels.
class Scaler {
  public:
    Scaler(int width, int height)
        : viewSize(static_cast<float>(width), static_cast<float>(height)),
          scale(std::min(viewSize.x / kDesignWidth, viewSize.y / kDesignHeight)),
          offset((viewSize - (glm::vec2(kDesignWidth, kDesignHeight) * scale)) * kHalf) {}

    Rect rect(const Rect &place) const {
        return {
            .x = offset.x + (place.x * scale),
            .y = offset.y + (place.y * scale),
            .w = place.w * scale,
            .h = place.h * scale,
        };
    }

    Text2d text(glm::vec2 pos, float size, glm::vec4 color, std::string content) const {
        return {
            .pos = offset + (pos * scale),
            .size = size * scale,
            .color = color,
            .text = std::move(content),
        };
    }

    Rect view() const { return {.x = 0.0f, .y = 0.0f, .w = viewSize.x, .h = viewSize.y}; }

  private:
    glm::vec2 viewSize;
    float scale;
    glm::vec2 offset;
};

void addCentred(DrawList2d &list, const Scaler &scaler, const Font &font, float y, float size,
                glm::vec4 color, const std::string &content) {
    if (content.empty()) {
        return;
    }
    const float left = (kDesignWidth - font.textWidth(content, size)) * kHalf;
    list.texts.push_back(scaler.text({left, y}, size, color, content));
}

// The bans and the picks of one team as a column of names.
void addDraftList(DrawList2d &list, const Scaler &scaler, const DraftState &draft, std::size_t team,
                  float left) {
    const std::span<const CharacterRow> roster = characterTable();
    float y = kListTop;
    const auto line = [&](float indent, float size, glm::vec4 color, std::string content) {
        list.texts.push_back(scaler.text({left + indent, y}, size, color, std::move(content)));
        y += kListPitch;
    };
    const auto names = [&](const auto &ids) {
        for (const uint8_t id : ids) {
            if (id < roster.size()) {
                line(kListIndent, kListTextSize, kTextColor, std::string(roster[id].codeName));
            }
        }
    };
    line(0.0f, kListHeadSize, kTextColor, team == 0 ? "TEAM A (you)" : "TEAM B");
    y += kListPitch * kHalf;
    line(0.0f, kListTextSize, kNoteColor, "Bans");
    names(draft.bans.at(team));
    line(0.0f, kListTextSize, kNoteColor, "Picks");
    names(draft.picks.at(team));
}

} // namespace

MenuLayout menuLayout(const MenuView &view, const Font &font) {
    MenuLayout layout;
    const Scaler scaler(view.width, view.height);
    if (!view.underScoreboard) {
        // Darkens the frozen match of a pause. The scoreboard of the match end stays bright.
        layout.list.quads.push_back({.rect = scaler.view(), .color = kShadeColor});
        addCentred(layout.list, scaler, font, kTitleY, kTitleSize, kTextColor, view.title);
        addCentred(layout.list, scaler, font, kNoteY, kNoteSize, kNoteColor, view.note);
    }
    if (view.draft) {
        addDraftList(layout.list, scaler, *view.draft, 0, kListLeftA);
        addDraftList(layout.list, scaler, *view.draft, 1, kListLeftB);
    }

    const float top = view.underScoreboard ? kScoreboardRowsTop : kRowsTop;
    const auto count = static_cast<float>(std::max<std::size_t>(view.rows.size(), 1));
    const float pitch = std::min(kMaxRowPitch, (kRowsBottom - top) / count);
    const float height = pitch - kRowGap;
    const float size = std::min(kMaxRowTextSize, height * kRowTextShare);
    for (std::size_t i = 0; i < view.rows.size(); ++i) {
        const MenuRow &row = view.rows[i];
        const int index = static_cast<int>(i);
        const Rect place{
            .x = kRowLeft,
            .y = top + (pitch * static_cast<float>(i)),
            .w = kRowWidth,
            .h = height,
        };
        glm::vec4 color = kRowColor;
        if (index == view.selected) {
            color = kSelectedRowColor;
        } else if (index == view.pointed && row.enabled) {
            color = kPointedRowColor;
        }
        layout.rows.push_back(scaler.rect(place));
        layout.list.quads.push_back({.rect = layout.rows.back(), .color = color});

        const float textY = place.y + ((height - size) * kHalf);
        layout.list.texts.push_back(scaler.text({place.x + kRowPadding, textY}, size,
                                                row.enabled ? kTextColor : kDisabledColor,
                                                row.label));
        if (!row.value.empty()) {
            const float right = place.x + place.w - kRowPadding;
            layout.list.texts.push_back(
                scaler.text({right - font.textWidth(row.value, size), textY}, size,
                            row.enabled ? kValueColor : kDisabledColor, row.value));
        }
    }
    return layout;
}

int menuRowAt(const MenuLayout &layout, glm::vec2 point) {
    for (std::size_t i = 0; i < layout.rows.size(); ++i) {
        const Rect &row = layout.rows[i];
        if (point.x >= row.x && point.x < row.x + row.w && point.y >= row.y &&
            point.y < row.y + row.h) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

} // namespace p341
