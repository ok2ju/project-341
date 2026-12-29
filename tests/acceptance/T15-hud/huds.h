#pragma once

// Helpers for the tests of T15: the font of the assets, a state after `load`, the layout of a
// view, the items of one element, the checks "on screen", "ranges" and "bounds" as text, the inner
// edges of the crosshair, and a `HudState` as text. The maps, the player helpers, the state
// helpers, the round helpers, the zone helpers, the shot helpers and the weapon helpers come from
// the locked folders of T06, T07, T08, T10, T11, T12 and T13 (plan.md, Interface).

#include <doctest/doctest.h>

#include "render/camera.h"
#include "render/draw2d.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/weapon.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"
#include "ui/hud.h"

#include "acceptance/T06-player-movement/fixture_maps.h"
#include "acceptance/T07-player-collision/players.h"
#include "acceptance/T08-world-rendering-and-camera/scene.h"
#include "acceptance/T10-teams-spawns-and-rounds/rounds.h"
#include "acceptance/T11-zone/zone.h"
#include "acceptance/T12-base-weapon-and-damage/shots.h"
#include "acceptance/T13-spread-recoil-and-reload/weapons.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace huds {

// The tolerance of plan.md for a distance on screen, in pixels.
inline constexpr float kPixelTolerance = 0.01f;

struct Size {
    int width;
    int height;
};

// The four sizes of criterion A1. Index 1 is the design space of the HUD.
inline constexpr std::array<Size, 4> kSizes{
    {{1280, 720}, {1920, 1080}, {2560, 1440}, {3440, 1440}}};
inline constexpr Size kDesignSize = kSizes[1];

inline std::string text(Size size) {
    return std::to_string(size.width) + "x" + std::to_string(size.height);
}

// `C` of plan.md.
inline glm::vec2 centreOf(Size size) {
    return {static_cast<float>(size.width) / 2.0f, static_cast<float>(size.height) / 2.0f};
}

inline constexpr std::array<p341::HudElement, p341::kHudElementCount> kElements{
    p341::HudElement::Crosshair,  p341::HudElement::HitMarker,
    p341::HudElement::Health,     p341::HudElement::Ammo,
    p341::HudElement::RoundTimer, p341::HudElement::RoundScore,
    p341::HudElement::AliveCount, p341::HudElement::Zone,
    p341::HudElement::KillFeed,   p341::HudElement::RoundBanner,
    p341::HudElement::Scoreboard, p341::HudElement::TeammateMarkers,
    p341::HudElement::TeamHealth, p341::HudElement::SpectatorLine,
    p341::HudElement::Shield,     p341::HudElement::Skills,
    p341::HudElement::NameTags,
};

inline const char *name(p341::HudElement element) {
    switch (element) {
    case p341::HudElement::Crosshair:
        return "Crosshair";
    case p341::HudElement::HitMarker:
        return "HitMarker";
    case p341::HudElement::Health:
        return "Health";
    case p341::HudElement::Ammo:
        return "Ammo";
    case p341::HudElement::RoundTimer:
        return "RoundTimer";
    case p341::HudElement::RoundScore:
        return "RoundScore";
    case p341::HudElement::AliveCount:
        return "AliveCount";
    case p341::HudElement::Zone:
        return "Zone";
    case p341::HudElement::KillFeed:
        return "KillFeed";
    case p341::HudElement::RoundBanner:
        return "RoundBanner";
    case p341::HudElement::Scoreboard:
        return "Scoreboard";
    case p341::HudElement::TeammateMarkers:
        return "TeammateMarkers";
    case p341::HudElement::TeamHealth:
        return "TeamHealth";
    case p341::HudElement::SpectatorLine:
        return "SpectatorLine";
    case p341::HudElement::Shield:
        return "Shield";
    case p341::HudElement::Skills:
        return "Skills";
    case p341::HudElement::NameTags:
        return "NameTags";
    }
    return "?";
}

// `playerName` of plan.md, written out here so that a text check has its own value.
inline std::string nameOf(int slot) { return "Player " + std::to_string(slot + 1); }

// --- The font ------------------------------------------------------------------------------------

inline std::string fontPath() {
    return std::string(P341_ASSET_DIR) + "/" + std::string(p341::kFontFile);
}

// The font of the assets, loaded once.
inline const p341::Font &font() {
    static p341::Font loaded;
    static const p341::FontStart start = loaded.load(fontPath());
    INFO(start.message);
    REQUIRE(start.ok);
    return loaded;
}

// --- The config and the state --------------------------------------------------------------------

// The neutral config with the limits of a real match: 5v5 and the default ticks of the freeze, the
// zone and the round limit.
inline p341::MatchConfig matchConfig() {
    const p341::MatchConfig defaults;
    p341::MatchConfig config = p341::neutralMatchConfig();
    config.teamSize = p341::kMaxTeamSize;
    config.freezeTicks = defaults.freezeTicks;
    config.zoneUnlockTicks = defaults.zoneUnlockTicks;
    config.zoneWinTicks = defaults.zoneWinTicks;
    config.roundLimitTicks = defaults.roundLimitTicks;
    return config;
}

// `state()` after `load` on the zone map with `config.teamSize` spawn points per side: `Freeze`
// with a timer of 0, and every active player alive on its spawn point with full health.
inline p341::WorldState loadedState(const p341::MatchConfig &config) {
    const p341::MapData map = zone::zoneMap(config.teamSize);
    p341::World world;
    players::loadWorld(world, map, config);
    return world.state();
}

// --- The layout ----------------------------------------------------------------------------------

inline p341::HudLayout layoutOf(const p341::WorldState &state, const p341::MatchConfig &config,
                                int viewSlot, Size size, const p341::HudState &hud = {},
                                float horizontalFov = p341::kDefaultHorizontalFov) {
    const p341::HudView view{state, config, viewSlot, size.width, size.height, horizontalFov};
    return p341::hudLayout(view, hud, font());
}

inline const p341::HudItems &itemsOf(const p341::HudLayout &layout, p341::HudElement element) {
    return layout.elements[static_cast<std::size_t>(element)];
}

inline bool isShown(const p341::HudLayout &layout, p341::HudElement element) {
    const p341::HudItems &items = itemsOf(layout, element);
    return items.quadCount > 0 || items.textCount > 0;
}

// The names of the shown elements in the order of `HudElement`: "Crosshair Health Ammo".
inline std::string shownElements(const p341::HudLayout &layout) {
    std::string names;
    for (const p341::HudElement element : kElements) {
        if (isShown(layout, element)) {
            names += names.empty() ? "" : " ";
            names += name(element);
        }
    }
    return names;
}

inline bool isInList(int first, int count, std::size_t size) {
    return count >= 0 && (count == 0 || (first >= 0 && static_cast<std::size_t>(first) +
                                                               static_cast<std::size_t>(count) <=
                                                           size));
}

// The rule "`list` holds the items of the shown elements and no other item, and the ranges of two
// elements do not overlap". "" when it holds, else the first item or element that breaks it.
inline std::string rangeErrors(const p341::HudLayout &layout) {
    std::vector<int> quadOwners(layout.list.quads.size(), 0);
    std::vector<int> textOwners(layout.list.texts.size(), 0);
    for (const p341::HudElement element : kElements) {
        const p341::HudItems &items = itemsOf(layout, element);
        if (!isInList(items.firstQuad, items.quadCount, quadOwners.size()) ||
            !isInList(items.firstText, items.textCount, textOwners.size())) {
            return std::string(name(element)) + " has a range outside the list";
        }
        for (int i = 0; i < items.quadCount; ++i) {
            ++quadOwners[static_cast<std::size_t>(items.firstQuad + i)];
        }
        for (int i = 0; i < items.textCount; ++i) {
            ++textOwners[static_cast<std::size_t>(items.firstText + i)];
        }
    }
    for (std::size_t i = 0; i < quadOwners.size(); ++i) {
        if (quadOwners[i] != 1) {
            return "quad " + std::to_string(i) + " belongs to " + std::to_string(quadOwners[i]) +
                   " elements";
        }
    }
    for (std::size_t i = 0; i < textOwners.size(); ++i) {
        if (textOwners[i] != 1) {
            return "text " + std::to_string(i) + " \"" + layout.list.texts[i].text +
                   "\" belongs to " + std::to_string(textOwners[i]) + " elements";
        }
    }
    return "";
}

// The quads of `element`, in the order of the list.
inline std::vector<p341::Quad2d> quadItems(const p341::HudLayout &layout,
                                           p341::HudElement element) {
    REQUIRE(rangeErrors(layout) == "");
    const p341::HudItems &items = itemsOf(layout, element);
    if (items.quadCount == 0) {
        return {};
    }
    const auto first = layout.list.quads.begin() + items.firstQuad;
    return {first, first + items.quadCount};
}

// The texts of `element`, in the order of the list.
inline std::vector<p341::Text2d> textItems(const p341::HudLayout &layout,
                                           p341::HudElement element) {
    REQUIRE(rangeErrors(layout) == "");
    const p341::HudItems &items = itemsOf(layout, element);
    if (items.textCount == 0) {
        return {};
    }
    const auto first = layout.list.texts.begin() + items.firstText;
    return {first, first + items.textCount};
}

inline std::string joined(const std::vector<std::string> &texts) {
    std::string line;
    for (const std::string &part : texts) {
        line += line.empty() ? "" : " | ";
        line += part;
    }
    return line;
}

// The texts of `element` as one line: "TEAM A | 24% | 99%". "" when it has no text.
inline std::string textsOf(const p341::HudLayout &layout, p341::HudElement element) {
    std::vector<std::string> texts;
    for (const p341::Text2d &item : textItems(layout, element)) {
        texts.push_back(item.text);
    }
    return joined(texts);
}

// --- Rects ---------------------------------------------------------------------------------------

inline std::string text(const p341::Rect &rect) {
    return "(" + movement::num(rect.x) + ", " + movement::num(rect.y) + ", " +
           movement::num(rect.w) + ", " + movement::num(rect.h) + ")";
}

// Inside the Rect (0, 0, width, height), with `w` > 0 and `h` > 0.
inline bool isOnScreen(const p341::Rect &rect, Size size) {
    return rect.w > 0.0f && rect.h > 0.0f && rect.x >= 0.0f && rect.y >= 0.0f &&
           rect.x + rect.w <= static_cast<float>(size.width) &&
           rect.y + rect.h <= static_cast<float>(size.height);
}

inline bool contains(const p341::Rect &rect, glm::vec2 point) {
    return point.x >= rect.x && point.x <= rect.x + rect.w && point.y >= rect.y &&
           point.y <= rect.y + rect.h;
}

// The smallest Rect around `a` and `b`.
inline p341::Rect around(const p341::Rect &a, const p341::Rect &b) {
    const float left = std::min(a.x, b.x);
    const float top = std::min(a.y, b.y);
    const float right = std::max(a.x + a.w, b.x + b.w);
    const float bottom = std::max(a.y + a.h, b.y + b.h);
    return {left, top, right - left, bottom - top};
}

// The rule "On screen" of plan.md for one layout: every quad, every `textRect` and the `bounds` of
// every shown element. "" when it holds, else the count and the first item that breaks it.
inline std::string offScreen(const p341::HudLayout &layout, Size size) {
    int count = 0;
    std::string first;
    const auto check = [&](const std::string &what, const p341::Rect &rect) {
        if (!isOnScreen(rect, size)) {
            first = count == 0 ? what + " " + text(rect) : first;
            ++count;
        }
    };
    for (std::size_t i = 0; i < layout.list.quads.size(); ++i) {
        check("quad " + std::to_string(i), layout.list.quads[i].rect);
    }
    for (std::size_t i = 0; i < layout.list.texts.size(); ++i) {
        const p341::Text2d &item = layout.list.texts[i];
        check("text " + std::to_string(i) + " \"" + item.text + "\"", p341::textRect(font(), item));
    }
    for (const p341::HudElement element : kElements) {
        if (isShown(layout, element)) {
            check(std::string("the bounds of ") + name(element), itemsOf(layout, element).bounds);
        }
    }
    return count == 0 ? "" : std::to_string(count) + " off screen, the first is " + first;
}

// The rule of `HudItems::bounds`: the smallest Rect around the quads and the `textRect` of the
// texts of the element. "" when it holds for every shown element, else the first that breaks it.
inline std::string boundsErrors(const p341::HudLayout &layout) {
    for (const p341::HudElement element : kElements) {
        if (!isShown(layout, element)) {
            continue;
        }
        std::optional<p341::Rect> items;
        for (const p341::Quad2d &quad : quadItems(layout, element)) {
            items = items ? around(*items, quad.rect) : quad.rect;
        }
        for (const p341::Text2d &item : textItems(layout, element)) {
            const p341::Rect rect = p341::textRect(font(), item);
            items = items ? around(*items, rect) : rect;
        }
        const p341::Rect &bounds = itemsOf(layout, element).bounds;
        const bool isSame =
            std::abs(bounds.x - items->x) <= kPixelTolerance &&
            std::abs(bounds.y - items->y) <= kPixelTolerance &&
            std::abs((bounds.x + bounds.w) - (items->x + items->w)) <= kPixelTolerance &&
            std::abs((bounds.y + bounds.h) - (items->y + items->h)) <= kPixelTolerance;
        if (!isSame) {
            return std::string(name(element)) + " has the bounds " + text(bounds) +
                   " around the items " + text(*items);
        }
    }
    return "";
}

// --- The crosshair -------------------------------------------------------------------------------

// The distance from `C` to the inner edge of the crosshair quad on each side of it.
struct CrosshairGaps {
    float right = 0.0f;
    float left = 0.0f;
    float above = 0.0f;
    float under = 0.0f;
};

inline std::string text(const std::optional<CrosshairGaps> &gaps) {
    if (!gaps) {
        return "no crosshair of four quads on four sides";
    }
    return "right " + movement::num(gaps->right) + ", left " + movement::num(gaps->left) +
           ", above " + movement::num(gaps->above) + ", under " + movement::num(gaps->under);
}

// Empty when the crosshair is not four quads and no text, or when the quads are not one on each
// side of `C`. The side of a quad comes from its centre: the quad furthest right is the right one.
inline std::optional<CrosshairGaps> crosshairGaps(const p341::HudLayout &layout, Size size) {
    const std::vector<p341::Quad2d> quads = quadItems(layout, p341::HudElement::Crosshair);
    if (quads.size() != 4U || itemsOf(layout, p341::HudElement::Crosshair).textCount != 0) {
        return std::nullopt;
    }
    const auto centre = [&quads](std::size_t i) {
        const p341::Rect &rect = quads[i].rect;
        return glm::vec2(rect.x + rect.w / 2.0f, rect.y + rect.h / 2.0f);
    };
    std::size_t right = 0;
    std::size_t left = 0;
    std::size_t above = 0;
    std::size_t under = 0;
    for (std::size_t i = 1; i < quads.size(); ++i) {
        right = centre(i).x > centre(right).x ? i : right;
        left = centre(i).x < centre(left).x ? i : left;
        above = centre(i).y < centre(above).y ? i : above; // Y grows down
        under = centre(i).y > centre(under).y ? i : under;
    }
    if (std::set<std::size_t>{right, left, above, under}.size() != 4U) {
        return std::nullopt;
    }
    const glm::vec2 c = centreOf(size);
    return CrosshairGaps{
        quads[right].rect.x - c.x,
        c.x - (quads[left].rect.x + quads[left].rect.w),
        c.y - (quads[above].rect.y + quads[above].rect.h),
        quads[under].rect.y - c.y,
    };
}

// True when each of the four inner edges is `expected` pixels from `C`.
inline bool hasGap(const std::optional<CrosshairGaps> &gaps, float expected) {
    return gaps && std::abs(gaps->right - expected) <= kPixelTolerance &&
           std::abs(gaps->left - expected) <= kPixelTolerance &&
           std::abs(gaps->above - expected) <= kPixelTolerance &&
           std::abs(gaps->under - expected) <= kPixelTolerance;
}

// --- The HUD state -------------------------------------------------------------------------------

inline p341::GameEvent eventOf(p341::EventType type, int player, int other, p341::HitZone zone) {
    p341::GameEvent event;
    event.type = type;
    event.player = static_cast<std::uint8_t>(player);
    event.other = static_cast<std::uint8_t>(other);
    event.zone = zone;
    return event;
}

inline p341::GameEvent deathOf(int victim, int killer, p341::HitZone zone) {
    return eventOf(p341::EventType::Death, victim, killer, zone);
}

inline p341::GameEvent damageOf(int victim, int attacker, p341::HitZone zone) {
    return eventOf(p341::EventType::Damage, victim, attacker, zone);
}

// One call of `tickHud` with `events`.
inline void tick(p341::HudState &hud, int viewSlot, const std::vector<p341::GameEvent> &events) {
    p341::tickHud(hud, events, viewSlot);
}

// `calls` calls of `tickHud` with no event.
inline void idle(p341::HudState &hud, int viewSlot, int calls) {
    for (int i = 0; i < calls; ++i) {
        tick(hud, viewSlot, {});
    }
}

// One used row of the feed as text: "[0>5 Head 625]" for killer 0, victim 5 and 625 ticks left.
inline std::string feedRow(int killer, int victim, p341::HitZone zone, std::int32_t ticksLeft) {
    return "[" + std::to_string(killer) + ">" + std::to_string(victim) + " " + shots::name(zone) +
           " " + std::to_string(ticksLeft) + "]";
}

// The fields of a HudState as text: "feed [0>5 Head 625] [5>1 None 600], marker 25 Body". Only
// the first `feedCount` rows count.
inline std::string text(const p341::HudState &hud) {
    REQUIRE(hud.feedCount >= 0);
    REQUIRE(hud.feedCount <= p341::kMaxKillFeedRows);
    std::string line = "feed";
    for (int i = 0; i < hud.feedCount; ++i) {
        const p341::KillFeedRow &row = hud.feed[static_cast<std::size_t>(i)];
        line += " " + feedRow(row.killer, row.victim, row.zone, row.ticksLeft);
    }
    return line + ", marker " + std::to_string(hud.hitMarkerTicks) + " " +
           shots::name(hud.hitMarkerZone);
}

// A HudState with no row and no hit marker, as text.
inline constexpr const char *kEmptyHud = "feed, marker 0 None";

} // namespace huds
