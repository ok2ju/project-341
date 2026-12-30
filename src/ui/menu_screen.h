#pragma once

#include "render/draw2d.h"
#include "sim/draft.h"

#include <glm/glm.hpp>

#include <optional>
#include <string>
#include <vector>

namespace p341 {

// The picture of one menu screen (PLAN 10): plain rows become quads and texts. It knows no screen
// by name and needs no window.

struct MenuRow {
    std::string label;
    std::string value;   // at the right end of the row. May be empty
    bool enabled = true; // false: shown, but it cannot be selected
};

struct MenuView {
    std::string title;
    std::string note; // under the title. May be empty
    std::vector<MenuRow> rows;
    int selected = 0;
    int pointed = -1;                // the row under the mouse, -1: none
    std::optional<DraftState> draft; // shows the bans and the picks of both teams
    bool underScoreboard = false;    // the rows stand below the match-end scoreboard, with no title
    int width = 0;                   // in pixels, above 0
    int height = 0;
};

struct MenuLayout {
    DrawList2d list;
    std::vector<Rect> rows; // in pixels, one for each row of the view, in its order
};

MenuLayout menuLayout(const MenuView &view, const Font &font);

// The row at `point`, in pixels. The left and the top edge belong to a row, the other two do not.
// -1: no row.
int menuRowAt(const MenuLayout &layout, glm::vec2 point);

} // namespace p341
