#include "looks.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace huds;
using looks::kViewer;
using teamview::Frame;

namespace {

constexpr int kMate = 1;

// --- Names ---------------------------------------------------------------------------------------

// The characters of the ten slots in the tests of the names, as code names. "" is no character.
constexpr std::array<const char *, kMaxPlayers> kCast{"Bolt", "Mast", "",     "Mast", "Bolt",
                                                      "Mast", "Bolt", "Bolt", "",     "Mast"};

std::string castName(int slot) {
    const std::string name = kCast[static_cast<std::size_t>(slot)];
    return name.empty() ? nameOf(slot) : name;
}

Frame castFrame() {
    Frame frame = teamview::playingFrame();
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        const std::string name = kCast[static_cast<std::size_t>(slot)];
        scene::playerOf(frame.state, slot).character = name.empty() ? kNone : loadout::idOf(name);
    }
    frame.camera = teamview::cameraAt(scene::playerOf(frame.state, kViewer).origin);
    teamview::lineUpTeam(frame.state, kViewer, frame.camera);
    return frame;
}

// The names among the texts of `element`, in the order of the list.
std::string namesIn(const HudLayout &layout, HudElement element) {
    std::vector<std::string> names;
    for (const Text2d &item : textItems(layout, element)) {
        if (item.text == "Bolt" || item.text == "Mast" || item.text.starts_with("Player ")) {
            names.push_back(item.text);
        }
    }
    return joined(names);
}

std::string castNames(const std::vector<int> &slots) {
    std::vector<std::string> names;
    for (const int slot : slots) {
        names.push_back(castName(slot));
    }
    return joined(names);
}

// --- Icons ---------------------------------------------------------------------------------------

constexpr std::int32_t kWrongCooldown = 77 * kTickRate; // of every player that is not in view

struct Icon {
    Rect panel;
    std::vector<Quad2d> glyph;
    std::string text; // the texts over the panel
};

bool isWithin(const Rect &inner, const Rect &outer) {
    return inner.x >= outer.x - kPixelTolerance && inner.y >= outer.y - kPixelTolerance &&
           inner.x + inner.w <= outer.x + outer.w + kPixelTolerance &&
           inner.y + inner.h <= outer.y + outer.h + kPixelTolerance;
}

// The three icons of the layout, from the left. The first three quads are the panels. Every other
// quad and the middle of every text must be on one of them.
std::vector<Icon> iconsOf(const HudLayout &layout) {
    const std::vector<Quad2d> quads = quadItems(layout, HudElement::Skills);
    REQUIRE(quads.size() >= 6U);
    std::vector<Icon> icons;
    for (std::size_t i = 0; i < 3U; ++i) {
        icons.push_back({quads[i].rect, {}, ""});
    }
    CHECK(icons[0].panel.x + icons[0].panel.w <= icons[1].panel.x);
    CHECK(icons[1].panel.x + icons[1].panel.w <= icons[2].panel.x);
    int astray = 0;
    for (std::size_t i = 3; i < quads.size(); ++i) {
        const auto icon = std::find_if(icons.begin(), icons.end(), [&](const Icon &candidate) {
            return isWithin(quads[i].rect, candidate.panel);
        });
        if (icon == icons.end()) {
            ++astray;
        } else {
            icon->glyph.push_back(quads[i]);
        }
    }
    for (const Text2d &item : textItems(layout, HudElement::Skills)) {
        const Rect line = textRect(font(), item);
        const glm::vec2 middle(line.x + line.w / 2.0f, line.y + line.h / 2.0f);
        const auto icon = std::find_if(icons.begin(), icons.end(), [&](const Icon &candidate) {
            return contains(candidate.panel, middle);
        });
        if (icon == icons.end()) {
            ++astray;
        } else {
            icon->text += item.text;
        }
    }
    CHECK(astray == 0);
    for (const Icon &icon : icons) {
        CHECK_FALSE(icon.glyph.empty());
    }
    return icons;
}

// The quads of two glyphs lie on the same places of their panels.
bool sameShape(const Icon &a, const Icon &b) {
    if (a.glyph.size() != b.glyph.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.glyph.size(); ++i) {
        const Rect &p = a.glyph[i].rect;
        const Rect &q = b.glyph[i].rect;
        if (std::abs((p.x - a.panel.x) - (q.x - b.panel.x)) > kPixelTolerance ||
            std::abs((p.y - a.panel.y) - (q.y - b.panel.y)) > kPixelTolerance ||
            std::abs(p.w - q.w) > kPixelTolerance || std::abs(p.h - q.h) > kPixelTolerance) {
            return false;
        }
    }
    return true;
}

// The seconds of `ticks`, rounded up. "" when the skill is ready.
std::string cooldownText(std::int32_t ticks) {
    return ticks == 0 ? "" : std::to_string((ticks + kTickRate - 1) / kTickRate);
}

// The icon shows a skill of `character` with `ticks` to wait.
void checkIcon(const Icon &icon, std::uint8_t character, SkillCategory category,
               std::int32_t ticks) {
    CAPTURE(static_cast<int>(category));
    CAPTURE(ticks);
    const SkillRow row =
        skills::skillRow(skills::columnOf(skills::characterRow(character), category));
    CHECK(icon.text == cooldownText(ticks));
    for (const Quad2d &quad : icon.glyph) {
        CHECK_NEAR(glm::vec3(quad.color), row.colour);
        if (ticks == 0) {
            CHECK(quad.color.a == 1.0f);
        } else {
            CHECK(quad.color.a < 1.0f);
            CHECK(quad.color.a > 0.0f);
        }
    }
}

// Every player has `character` and `kWrongCooldown`. The one in view is ready.
Frame iconFrame(std::uint8_t character) {
    Frame frame = looks::skillFrame(character);
    for (PlayerState &player : frame.state.players) {
        player.cooldowns.fill(kWrongCooldown);
    }
    scene::playerOf(frame.state, kViewer).cooldowns = {};
    return frame;
}

HudLayout layoutOf(const Frame &frame) { return looks::layoutOf(frame, nullptr, kDesignSize); }

struct HiddenRow {
    const char *name;
    Frame frame;
};

// What hides an element of the view slot, from a frame that shows it.
std::vector<HiddenRow> hiddenRows(const Frame &shown) {
    std::vector<HiddenRow> rows;
    Frame dead = shown;
    teamview::setDead(dead.state, dead.viewSlot);
    rows.push_back({"a dead view slot", dead});
    Frame tab = shown;
    tab.scoreboardOn = true;
    rows.push_back({"the scoreboard", tab});
    Frame ended = shown;
    ended.state.phase = MatchPhase::MatchEnd;
    ended.state.roundsWon = {1, 0};
    rows.push_back({"the end of the match", ended});
    return rows;
}

} // namespace

// Criterion R8 (PLAN 10, decisions 132 and 472), and the worry "the HUD shows the name of the wrong
// player".
TEST_CASE("names: every element shows the code name of the character of its player") {
    const Frame frame = castFrame();
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        CAPTURE(slot);
        CHECK(playerName(frame.state, slot) == castName(slot));
        CHECK(playerName(slot) == nameOf(slot));
    }

    const HudLayout layout = layoutOf(frame);
    CHECK(namesIn(layout, HudElement::TeammateMarkers) == castNames({1, 2, 3, 4}));
    CHECK(namesIn(layout, HudElement::TeamHealth) == castNames({1, 2, 3, 4}));

    Frame feed = frame;
    const auto feedRow = [](int killer, int victim) {
        return KillFeedRow{.killer = static_cast<std::uint8_t>(killer),
                           .victim = static_cast<std::uint8_t>(victim),
                           .zone = HitZone::Head,
                           .ticksLeft = kKillFeedTicks};
    };
    feed.hud.feed[0] = feedRow(1, 6);
    feed.hud.feed[1] = feedRow(8, 4);
    feed.hud.feed[2] = feedRow(3, 3);
    feed.hud.feedCount = 3;
    CHECK(textsOf(layoutOf(feed), HudElement::KillFeed) ==
          "Mast > Bolt (head) | Player 9 > Bolt (head) | Mast died");

    Frame tab = frame;
    tab.scoreboardOn = true;
    CHECK(namesIn(layoutOf(tab), HudElement::Scoreboard) ==
          castNames({0, 1, 2, 3, 4, 5, 6, 7, 8, 9}));

    Frame watching = frame;
    teamview::setDead(watching.state, kViewer);
    for (const int watched : {1, 2, 4}) {
        CAPTURE(watched);
        watching.viewSlot = watched;
        const std::string line = textsOf(layoutOf(watching), HudElement::SpectatorLine);
        CAPTURE(line);
        CHECK(line.starts_with(castName(watched) + " "));
    }
}

// Criterion R10 (PLAN 10, decisions 296 and 307).
TEST_CASE("shield: it shows the points of the view slot above 0 (table: 4 values and 3 hidden "
          "states)") {
    Frame frame = looks::skillFrame(kNone);
    for (PlayerState &player : frame.state.players) {
        player.shield = 7; // of every player that is not in view
    }
    PlayerState &viewer = scene::playerOf(frame.state, kViewer);
    for (const std::int32_t shield :
         {1, static_cast<int>(skills::guard().row().amount), kShieldCap}) {
        CAPTURE(shield);
        viewer.shield = shield;
        const HudLayout layout = layoutOf(frame);
        CHECK(textsOf(layout, HudElement::Shield) == std::to_string(shield));
        CHECK(itemsOf(layout, HudElement::Shield).quadCount >= 1); // the icon
        CHECK(textsOf(layout, HudElement::Health) == std::to_string(viewer.health));
    }
    for (const HiddenRow &row : hiddenRows(frame)) {
        CAPTURE(row.name);
        CHECK_FALSE(isShown(layoutOf(row.frame), HudElement::Shield));
    }
    viewer.shield = 0;
    CHECK_FALSE(isShown(layoutOf(frame), HudElement::Shield));

    // The human is dead and watches a teammate.
    viewer.shield = kShieldCap;
    scene::playerOf(frame.state, kMate).shield = 12;
    teamview::setDead(frame.state, kViewer);
    frame.viewSlot = kMate;
    CHECK(textsOf(layoutOf(frame), HudElement::Shield) == "12");
}

// Criterion R11 (PLAN 10, decision 296), and the worry "the HUD shows the cooldowns of the wrong
// player".
TEST_CASE("cooldowns: each icon shows the seconds of its own skill rounded up in the colour of the "
          "skill (table: each character with 3 categories and 5 waits)") {
    for (const std::uint8_t character : looks::characterIds()) {
        CAPTURE(looks::nameOfCharacter(character));
        for (const SkillCategory category : skills::kCategories) {
            const auto index = static_cast<std::size_t>(category);
            const std::int32_t full =
                skills::skillRow(skills::columnOf(skills::characterRow(character), category))
                    .cooldownTicks;
            REQUIRE(full > kTickRate + 1);
            for (const std::int32_t ticks : {0, 1, kTickRate, kTickRate + 1, full}) {
                Frame frame = iconFrame(character);
                scene::playerOf(frame.state, kViewer).cooldowns[index] = ticks;
                const std::vector<Icon> icons = iconsOf(layoutOf(frame));
                for (const SkillCategory shown : skills::kCategories) {
                    checkIcon(icons[static_cast<std::size_t>(shown)], character, shown,
                              shown == category ? ticks : 0);
                }
            }
        }
    }
}

TEST_CASE("cooldowns: the three categories have three glyphs and every character has the same ones "
          "and the icons are at the bottom centre") {
    const std::vector<Icon> first = iconsOf(layoutOf(iconFrame(skills::bolt())));
    CHECK_FALSE(sameShape(first[0], first[1]));
    CHECK_FALSE(sameShape(first[1], first[2]));
    CHECK_FALSE(sameShape(first[0], first[2]));
    for (const std::uint8_t character : looks::characterIds()) {
        CAPTURE(looks::nameOfCharacter(character));
        const std::vector<Icon> icons = iconsOf(layoutOf(iconFrame(character)));
        for (std::size_t i = 0; i < icons.size(); ++i) {
            CAPTURE(i);
            CHECK(sameShape(icons[i], first[i]));
        }
    }
    const glm::vec2 centre = centreOf(kDesignSize);
    CHECK(contains(first[1].panel, {centre.x, first[1].panel.y}));
    CHECK(first[1].panel.y > centre.y);
}

TEST_CASE("cooldowns: they are those of the player in view and hidden without a use for them "
          "(table: a watched player and 6 hidden states)") {
    // The human is a Bolt that waits. It is dead and watches a Mast.
    Frame frame = iconFrame(skills::bolt());
    scene::playerOf(frame.state, kViewer).cooldowns.fill(kWrongCooldown);
    PlayerState &watched = scene::playerOf(frame.state, kMate);
    watched.character = skills::mast();
    watched.cooldowns = {2 * kTickRate, 0, 9 * kTickRate};
    teamview::setDead(frame.state, kViewer);
    frame.viewSlot = kMate;
    const std::vector<Icon> icons = iconsOf(layoutOf(frame));
    for (const SkillCategory category : skills::kCategories) {
        const auto index = static_cast<std::size_t>(category);
        checkIcon(icons[index], skills::mast(), category, watched.cooldowns[index]);
    }

    std::vector<HiddenRow> rows = hiddenRows(iconFrame(skills::bolt()));
    Frame noCharacter = iconFrame(skills::bolt());
    scene::playerOf(noCharacter.state, kViewer).character = kNone;
    rows.push_back({"no character", noCharacter});
    Frame skillsOff = iconFrame(skills::bolt());
    skillsOff.config.skillsOn = false;
    rows.push_back({"skills off", skillsOff});
    Frame deadHuman = frame;
    teamview::setDead(deadHuman.state, kMate);
    rows.push_back({"a dead watched player", deadHuman});
    for (const HiddenRow &row : rows) {
        CAPTURE(row.name);
        CHECK_FALSE(isShown(layoutOf(row.frame), HudElement::Skills));
    }
}
