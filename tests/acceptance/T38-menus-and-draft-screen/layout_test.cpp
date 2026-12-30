#include "menus.h"

#include "render/draw2d.h"
#include "sim/world_state.h"
#include "ui/hud.h"
#include "ui/menu_screen.h"

#include "acceptance/T15-hud/huds.h"

#include <glm/glm.hpp>

#include <algorithm>

using namespace p341;
using namespace menus;

namespace {

constexpr std::array<huds::Size, 5> kViewSizes{
    {{1280, 720}, {1920, 1080}, {2560, 1440}, {3440, 1440}, {1024, 768}}};

constexpr float kTolerance = huds::kPixelTolerance;

struct NamedState {
    std::string name;
    MenuState state;
};

// Every screen that has rows, with its longest texts.
std::vector<NamedState> menuStates() {
    std::vector<NamedState> states = {
        {"main", mainMenu()},
        {"match setup", reach(Screen::MatchSetup, Hand::Mouse)},
        {"paused", reach(Screen::Paused, Hand::Mouse)},
        {"results", reach(Screen::Results, Hand::Mouse)},
        {"settings", reach(Screen::Settings, Hand::Mouse)},
        {"key bindings", reach(Screen::KeyBindings, Hand::Mouse)},
        {"key capture", reach(Screen::KeyCapture, Hand::Mouse)},
    };
    for (const MenuItemId id :
         {MenuItemId::Sensitivity, MenuItemId::HorizontalFov, MenuItemId::FrameLimit,
          MenuItemId::Resolution, MenuItemId::MasterVolume}) {
        states.push_back({"adjust " + name(id), click(reach(Screen::Settings, Hand::Mouse), id)});
    }

    // The longest names that SDL has for a key.
    Settings settings;
    const std::vector<std::string> longNames = {"Keypad Hexadecimal", "ThousandsSeparator",
                                                "MediaTrackPrevious", "Keypad MemSubtract",
                                                "Keypad MemMultiply"};
    for (std::size_t i = 0; i < longNames.size(); ++i) {
        CAPTURE(longNames[i]);
        REQUIRE(bindAction(settings.keys, static_cast<Action>(i), longNames[i]));
    }
    states.push_back(
        {"key bindings with long names", reach(Screen::KeyBindings, Hand::Mouse, settings)});
    states.push_back({"key capture with a refused key",
                      press(reach(Screen::KeyCapture, Hand::Mouse, settings), longNames.front())});

    for (const int teamSize : {1, kMaxTeamSize}) {
        const std::string teams = " of team size " + std::to_string(teamSize);
        MenuState state = startDraft(mainMenu(settingsOf(teamSize)), Hand::Mouse);
        states.push_back({"draft start" + teams, state});
        const std::uint8_t ban = freeCharacters(state.draft).front();
        state = click(state, MenuItemId::Character, int{ban});
        states.push_back({"draft after the ban" + teams, state});
        states.push_back({"finished draft" + teams, finishDraft(state, Hand::Mouse)});
    }
    return states;
}

glm::vec2 centreOf(const Rect &rect) { return {rect.x + rect.w / 2.0f, rect.y + rect.h / 2.0f}; }

// True when `inner` is in `outer`.
bool isInside(const Rect &inner, const Rect &outer) {
    return inner.x >= outer.x - kTolerance && inner.y >= outer.y - kTolerance &&
           inner.x + inner.w <= outer.x + outer.w + kTolerance &&
           inner.y + inner.h <= outer.y + outer.h + kTolerance;
}

bool touches(const Rect &a, const Rect &b) {
    return a.x + a.w > b.x + kTolerance && b.x + b.w > a.x + kTolerance &&
           a.y + a.h > b.y + kTolerance && b.y + b.h > a.y + kTolerance;
}

Rect viewRect(huds::Size size) {
    return {0.0f, 0.0f, static_cast<float>(size.width), static_cast<float>(size.height)};
}

// The texts that touch one of the rows.
int textsOnRows(const MenuLayout &layout) {
    return static_cast<int>(std::ranges::count_if(layout.list.texts, [&](const Text2d &item) {
        const Rect place = textRect(huds::font(), item);
        return !item.text.empty() && std::ranges::any_of(layout.rows, [&](const Rect &row) {
            return touches(place, row);
        });
    }));
}

// The place of `text` in the row, or empty when the row does not show the whole of it.
std::optional<Rect> placeIn(const MenuLayout &layout, const Rect &row, const std::string &text) {
    for (const Text2d &item : layout.list.texts) {
        const Rect place = textRect(huds::font(), item);
        if (item.text == text && isInside(place, row)) {
            return place;
        }
    }
    return std::nullopt;
}

} // namespace

// "Exact rules" of plan.md, `menuView`. The layout tests need it.
TEST_CASE("view: it has the row of each item and the selection and the draft of the screen (table: "
          "20 situations)") {
    const std::vector<NamedState> states = menuStates();
    REQUIRE(states.size() == 20U);
    for (const NamedState &named : states) {
        CAPTURE(named.name);
        const MenuView view = menuView(named.state, 1280, 720);
        const std::vector<MenuItem> items = menuItems(named.state);
        REQUIRE(view.rows.size() == items.size());
        for (std::size_t i = 0; i < items.size(); ++i) {
            CHECK(view.rows[i].label == items[i].row.label);
            CHECK(view.rows[i].value == items[i].row.value);
            CHECK(view.rows[i].enabled == items[i].row.enabled);
            CHECK_FALSE(items[i].row.label.empty());
        }
        CHECK(view.selected == named.state.selected);
        CHECK(view.width == 1280);
        CHECK(view.height == 720);
        const bool isDraft = named.state.screen == Screen::Draft;
        CHECK(view.draft.has_value() == isDraft);
        if (view.draft) {
            CHECK(*view.draft == named.state.draft);
        }
        CHECK(view.underScoreboard == (named.state.screen == Screen::Results));
    }
}

// Criterion R10 (PLAN 10), and the worries "a click hits the row above or below at another window
// size" and "the longest screen runs off the bottom at 1280x720".
TEST_CASE("layout: every row and text is in the view and a click hits the row that shows its text "
          "(table: 20 situations at 5 sizes)") {
    for (const NamedState &named : menuStates()) {
        for (const huds::Size size : kViewSizes) {
            CAPTURE(named.name);
            CAPTURE(huds::text(size));
            const MenuView view = menuView(named.state, size.width, size.height);
            const MenuLayout layout = menuLayout(view, huds::font());
            REQUIRE(layout.rows.size() == view.rows.size());

            for (const Text2d &item : layout.list.texts) {
                CAPTURE(item.text);
                CHECK(isInside(textRect(huds::font(), item), viewRect(size)));
            }
            for (std::size_t i = 0; i < layout.rows.size(); ++i) {
                const Rect &row = layout.rows[i];
                CAPTURE(i);
                CAPTURE(huds::text(row));
                CHECK(huds::isOnScreen(row, size));
                for (std::size_t other = i + 1; other < layout.rows.size(); ++other) {
                    CHECK_FALSE(touches(row, layout.rows[other]));
                }
                CHECK(menuRowAt(layout, centreOf(row)) == static_cast<int>(i));

                const std::optional<Rect> label = placeIn(layout, row, view.rows[i].label);
                CHECK_MESSAGE(label.has_value(), "the row shows its label ", view.rows[i].label);
                if (!view.rows[i].value.empty()) {
                    const std::optional<Rect> value = placeIn(layout, row, view.rows[i].value);
                    CHECK_MESSAGE(value.has_value(), "the row shows its value ",
                                  view.rows[i].value);
                    if (label && value) {
                        CHECK(value->x >= label->x + label->w - kTolerance);
                    }
                }
            }

            // Each point of a grid gives the row under it, or -1.
            for (int x = -40; x <= size.width + 40; x += 40) {
                for (int y = -9; y <= size.height + 9; y += 9) {
                    // Half a pixel keeps the points off the edges of whole pixels.
                    const glm::vec2 point(static_cast<float>(x) + 0.5f,
                                          static_cast<float>(y) + 0.5f);
                    int expected = -1;
                    for (std::size_t i = 0; i < layout.rows.size(); ++i) {
                        const Rect &row = layout.rows[i];
                        if (point.x >= row.x && point.x < row.x + row.w && point.y >= row.y &&
                            point.y < row.y + row.h) {
                            expected = static_cast<int>(i);
                        }
                    }
                    if (menuRowAt(layout, point) != expected) {
                        CAPTURE(point.x);
                        CAPTURE(point.y);
                        CHECK(menuRowAt(layout, point) == expected);
                    }
                }
            }

            // The lists of the draft stand beside the rows.
            if (view.draft) {
                MenuView plain = view;
                plain.draft = std::nullopt;
                const MenuLayout without = menuLayout(plain, huds::font());
                CHECK(textsOnRows(layout) == textsOnRows(without));
                if (view.draft->turnsDone > 0) {
                    CHECK(layout.list.texts.size() > without.list.texts.size());
                }
            }

            // Another selected row looks different.
            if (view.rows.size() > 1U) {
                MenuView other = view;
                other.selected = view.selected == 0 ? static_cast<int>(view.rows.size()) - 1 : 0;
                const MenuLayout moved = menuLayout(other, huds::font());
                const auto looks = [](const MenuLayout &shown) {
                    std::string line;
                    for (const Quad2d &quad : shown.list.quads) {
                        line += huds::text(quad.rect);
                        for (int channel = 0; channel < 4; ++channel) {
                            line += " " + std::to_string(quad.color[channel]);
                        }
                    }
                    for (const Text2d &item : shown.list.texts) {
                        line += item.text + std::to_string(item.pos.x) + "," +
                                std::to_string(item.pos.y);
                        for (int channel = 0; channel < 4; ++channel) {
                            line += " " + std::to_string(item.color[channel]);
                        }
                    }
                    return line;
                };
                CHECK(looks(moved) != looks(layout));
            }
        }
    }
}

// Criterion R10, last part (decision 305, PLAN 10 "Round and match screens").
TEST_CASE("layout: the result screen stands below the scoreboard of the match end (table: 5 "
          "sizes)") {
    const MatchConfig config = huds::matchConfig();
    WorldState state = huds::loadedState(config);
    state.phase = MatchPhase::MatchEnd;
    const MenuState results = reach(Screen::Results, Hand::Mouse);
    for (const huds::Size size : kViewSizes) {
        CAPTURE(huds::text(size));
        const HudLayout hud = huds::layoutOf(state, config, 0, size);
        const Rect panel = huds::itemsOf(hud, HudElement::Scoreboard).bounds;
        REQUIRE(huds::isShown(hud, HudElement::Scoreboard));
        MenuView view = menuView(results, size.width, size.height);
        view.title = "NO TITLE HERE"; // the scoreboard has its own one
        const MenuLayout layout = menuLayout(view, huds::font());
        REQUIRE_FALSE(layout.rows.empty());
        for (const Rect &row : layout.rows) {
            INFO("the row ", huds::text(row), " and the scoreboard ", huds::text(panel));
            CHECK_FALSE(touches(row, panel));
            CHECK(row.y >= panel.y + panel.h - kTolerance);
        }
        for (const Text2d &item : layout.list.texts) {
            CAPTURE(item.text);
            CHECK_FALSE(touches(textRect(huds::font(), item), panel));
            CHECK(item.text != view.title);
        }
    }
}

// `menuRowAt` of plan.md: the left and the top edge belong to the row, the other two do not.
TEST_CASE("layout: a point on an edge of a row belongs to the row on its right and below it") {
    MenuLayout layout;
    layout.rows = {{100.0f, 50.0f, 200.0f, 30.0f}, {100.0f, 80.0f, 200.0f, 30.0f}};
    struct Row {
        glm::vec2 point;
        int expected;
    };
    const std::vector<Row> rows = {
        {{100.0f, 50.0f}, 0},  {{299.0f, 79.0f}, 0},   {{99.0f, 60.0f}, -1},
        {{300.0f, 60.0f}, -1}, {{150.0f, 49.0f}, -1},  {{150.0f, 80.0f}, 1},
        {{100.0f, 109.0f}, 1}, {{150.0f, 110.0f}, -1}, {{300.0f, 80.0f}, -1},
    };
    for (const Row &row : rows) {
        CAPTURE(row.point.x);
        CAPTURE(row.point.y);
        CHECK(menuRowAt(layout, row.point) == row.expected);
    }
    CHECK(menuRowAt(MenuLayout{}, {0.0f, 0.0f}) == -1);
}
