#include "ui/hud.h"

#include "render/camera.h"
#include "render/models.h"
#include "render/renderer.h"
#include "sim/character.h"
#include "sim/skill.h"
#include "sim/trace.h"
#include "sim/weapon.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string_view>
#include <utility>

namespace p341 {

namespace {

// Every place below is in the design space. It is scaled to fit the view and centred in it.
constexpr float kDesignWidth = 1920.0f;
constexpr float kDesignHeight = 1080.0f;

constexpr float kHalf = 0.5f;

constexpr glm::vec4 kWhite{1.0f};
constexpr glm::vec4 kPanelColor{0.02f, 0.02f, 0.03f, 0.6f};
constexpr glm::vec4 kCrosshairColor{0.45f, 1.0f, 0.55f, 1.0f};
constexpr glm::vec4 kHeadHitColor{1.0f, 0.25f, 0.2f, 1.0f};
constexpr glm::vec4 kDeadColor{0.55f, 0.55f, 0.55f, 1.0f};

// What a panel shows around its text.
constexpr float kPanelPaddingX = 10.0f;
constexpr float kPanelPaddingY = 4.0f;

constexpr float kCrosshairLength = 12.0f;
constexpr float kHitMarkerStart = 8.0f; // from the centre, on both axes
constexpr float kHitMarkerSquare = 4.0f;
constexpr int kHitMarkerSteps = 4; // squares per diagonal

// The part of a text that is left of its place.
constexpr float kAlignLeft = 0.0f;
constexpr float kAlignCenter = 0.5f;
constexpr float kAlignRight = 1.0f;

struct TextPlace {
    float x; // of the point that `align` names
    float y; // of the top
    float size;
    float align; // one of the factors above
};

constexpr TextPlace kHealthPlace{.x = 85.0f, .y = 984.0f, .size = 64.0f, .align = kAlignLeft};
// Right of the health.
constexpr TextPlace kShieldPlace{.x = 290.0f, .y = 984.0f, .size = 64.0f, .align = kAlignLeft};
constexpr TextPlace kAmmoPlace{.x = 1880.0f, .y = 984.0f, .size = 64.0f, .align = kAlignRight};
constexpr TextPlace kTimerPlace{.x = 960.0f, .y = 24.0f, .size = 48.0f, .align = kAlignCenter};
constexpr TextPlace kScorePlaces[kTeamCount] = {
    {.x = 850.0f, .y = 24.0f, .size = 48.0f, .align = kAlignCenter},
    {.x = 1070.0f, .y = 24.0f, .size = 48.0f, .align = kAlignCenter},
};
constexpr TextPlace kAlivePlaces[kTeamCount] = {
    {.x = 781.0f, .y = 32.0f, .size = 32.0f, .align = kAlignLeft},
    {.x = 1147.0f, .y = 32.0f, .size = 32.0f, .align = kAlignLeft},
};
constexpr TextPlace kZonePlace{.x = 960.0f, .y = 92.0f, .size = 28.0f, .align = kAlignCenter};
constexpr TextPlace kZoneCounterPlaces[kTeamCount] = {
    {.x = 810.0f, .y = 92.0f, .size = 28.0f, .align = kAlignCenter},
    {.x = 1110.0f, .y = 92.0f, .size = 28.0f, .align = kAlignCenter},
};
// Of the first row.
constexpr TextPlace kFeedPlace{
    .x = 1880.0f,
    .y = 28.0f,
    .size = 26.0f,
    .align = kAlignRight,
};
constexpr float kFeedRowHeight = 42.0f;
constexpr TextPlace kBannerPlace{.x = 960.0f, .y = 240.0f, .size = 72.0f, .align = kAlignCenter};

// The team health list, over the health of the viewer. The places are those of the first row.
constexpr Rect kTeamRow{.x = 40.0f, .y = 790.0f, .w = 210.0f, .h = 26.0f};
constexpr TextPlace kTeamNamePlace{
    .x = kTeamRow.x,
    .y = kTeamRow.y,
    .size = kTeamRow.h,
    .align = kAlignLeft,
};
constexpr TextPlace kTeamHealthPlace{
    .x = kTeamRow.x + kTeamRow.w,
    .y = kTeamRow.y,
    .size = kTeamRow.h,
    .align = kAlignRight,
};
constexpr float kTeamRowHeight = 42.0f;
constexpr TextPlace kSpectatorPlace{
    .x = 960.0f,
    .y = 930.0f,
    .size = 28.0f,
    .align = kAlignCenter,
};

// A teammate marker. Its place is that of the player on the screen.
constexpr float kMarkerSquare = 10.0f;
constexpr float kMarkerTextSize = 20.0f;
constexpr float kMarkerGap = 2.0f; // between the square and the name

constexpr Rect kScoreboardPanel{.x = 440.0f, .y = 90.0f, .w = 1040.0f, .h = 870.0f};
constexpr TextPlace kTitlePlace{.x = 960.0f, .y = 110.0f, .size = 72.0f, .align = kAlignCenter};
constexpr TextPlace kFinalScorePlace{
    .x = 960.0f,
    .y = 195.0f,
    .size = 56.0f,
    .align = kAlignCenter,
};
// The headings of the four columns. The rows stand under them.
constexpr TextPlace kNameColumn{.x = 480.0f, .y = 290.0f, .size = 32.0f, .align = kAlignLeft};
constexpr TextPlace kKillsColumn{.x = 1000.0f, .y = 290.0f, .size = 32.0f, .align = kAlignRight};
constexpr TextPlace kDeathsColumn{.x = 1220.0f, .y = 290.0f, .size = 32.0f, .align = kAlignRight};
constexpr TextPlace kStateColumn{.x = 1320.0f, .y = 290.0f, .size = 32.0f, .align = kAlignLeft};
constexpr float kScoreRowHeight = 56.0f;
constexpr float kTeamGap = 24.0f; // between the rows of the two teams

// Two quads left of a text, at the text size 1.
constexpr Rect kHealthIcon[] = {
    {.x = 0.0f, .y = 0.42f, .w = 0.5f, .h = 0.16f},
    {.x = 0.17f, .y = 0.25f, .w = 0.16f, .h = 0.5f},
};
constexpr Rect kPlayerIcon[] = {
    {.x = 0.15f, .y = 0.2f, .w = 0.2f, .h = 0.2f},
    {.x = 0.03f, .y = 0.45f, .w = 0.44f, .h = 0.32f},
};
constexpr Rect kShieldIcon[] = {
    {.x = 0.03f, .y = 0.22f, .w = 0.44f, .h = 0.32f},
    {.x = 0.13f, .y = 0.54f, .w = 0.24f, .h = 0.22f},
};
constexpr float kIconRoom = 0.7f; // from the left end of the icon to the text

// The icons of the three skills, at the bottom centre. The place is that of the first panel.
constexpr Rect kSkillPanel{.x = 822.0f, .y = 972.0f, .w = 84.0f, .h = 84.0f};
constexpr float kSkillStep = 96.0f; // from one panel to the next
constexpr float kCooldownTextSize = 44.0f;
constexpr float kWaitingAlpha = 0.25f; // of the glyph of a skill that is not ready

// The glyphs, in a panel from (0, 0) to (1, 1). The quads do not overlap: a glyph with a low alpha
// would show it.
constexpr Rect kMovementGlyph[] = {
    // an arrow
    {.x = 0.44f, .y = 0.18f, .w = 0.12f, .h = 0.12f},
    {.x = 0.32f, .y = 0.30f, .w = 0.36f, .h = 0.12f},
    {.x = 0.20f, .y = 0.42f, .w = 0.60f, .h = 0.12f},
    {.x = 0.44f, .y = 0.54f, .w = 0.12f, .h = 0.28f},
};
constexpr Rect kControlGlyph[] = {
    // a target
    {.x = 0.20f, .y = 0.20f, .w = 0.60f, .h = 0.10f},
    {.x = 0.20f, .y = 0.70f, .w = 0.60f, .h = 0.10f},
    {.x = 0.20f, .y = 0.30f, .w = 0.10f, .h = 0.40f},
    {.x = 0.70f, .y = 0.30f, .w = 0.10f, .h = 0.40f},
    {.x = 0.43f, .y = 0.43f, .w = 0.14f, .h = 0.14f},
};
constexpr Rect kProtectGlyph[] = {
    // a shield
    {.x = 0.22f, .y = 0.20f, .w = 0.56f, .h = 0.32f},
    {.x = 0.30f, .y = 0.52f, .w = 0.40f, .h = 0.16f},
    {.x = 0.42f, .y = 0.68f, .w = 0.16f, .h = 0.12f},
};

struct SkillIcon {
    SkillCategory category;
    std::span<const Rect> glyph;
};

// From the left.
constexpr SkillIcon kSkillIcons[] = {
    {.category = SkillCategory::Movement, .glyph = kMovementGlyph},
    {.category = SkillCategory::Control, .glyph = kControlGlyph},
    {.category = SkillCategory::Protect, .glyph = kProtectGlyph},
};
static_assert(std::size(kSkillIcons) == kSkillsPerCharacter);

glm::vec4 textColor(int team) { return {teamColor(team), 1.0f}; }

std::string_view teamName(int team) { return team == 0 ? "TEAM A" : "TEAM B"; }

// Collects the items of one element after another.
class LayoutBuilder {
  public:
    LayoutBuilder(const Font &font, int width, int height)
        : textFont(font), viewSize(static_cast<float>(width), static_cast<float>(height)),
          pixelScale(std::min(viewSize.x / kDesignWidth, viewSize.y / kDesignHeight)),
          offset((viewSize - (glm::vec2(kDesignWidth, kDesignHeight) * pixelScale)) * kHalf) {}

    // Every item from here on belongs to `element`.
    void begin(HudElement element) {
        items = &layout.elements[static_cast<std::size_t>(element)];
        items->firstQuad = static_cast<int>(layout.list.quads.size());
        items->firstText = static_cast<int>(layout.list.texts.size());
    }

    void quadInPixels(const Rect &rect, glm::vec4 color) {
        addToBounds(rect);
        layout.list.quads.push_back({.rect = rect, .color = color});
        ++items->quadCount;
    }

    void quad(const Rect &rect, glm::vec4 color) {
        const glm::vec2 corner = toPixels({rect.x, rect.y});
        quadInPixels(
            {.x = corner.x, .y = corner.y, .w = rect.w * pixelScale, .h = rect.h * pixelScale},
            color);
    }

    // Returns the place of the text in the design space.
    Rect text(const TextPlace &place, std::string content, glm::vec4 color) {
        const float width = textFont.textWidth(content, place.size);
        const float left = place.x - (width * place.align);
        Text2d item{
            .pos = toPixels({left, place.y}),
            .size = place.size * pixelScale,
            .color = color,
            .text = std::move(content),
        };
        textInPixels(std::move(item));
        return {.x = left, .y = place.y, .w = width, .h = place.size};
    }

    // A square with a text over it. The middle of the bottom side of the square is on `anchor`, in
    // pixels. Not shown when a part of it is outside the view.
    void marker(glm::vec2 anchor, std::string content, glm::vec4 color) {
        const float side = kMarkerSquare * pixelScale;
        const Rect square{
            .x = anchor.x - (side * kHalf),
            .y = anchor.y - side,
            .w = side,
            .h = side,
        };
        const float size = kMarkerTextSize * pixelScale;
        const float width = textFont.textWidth(content, size);
        Text2d item{
            .pos = {anchor.x - (width * kHalf), square.y - (kMarkerGap * pixelScale) - size},
            .size = size,
            .color = color,
            .text = std::move(content),
        };
        if (isInView(square) && isInView(textRect(textFont, item))) {
            quadInPixels(square, color);
            textInPixels(std::move(item));
        }
    }

    // The background of the texts in `around`.
    void panel(const Rect &around) {
        quad(
            {
                .x = around.x - kPanelPaddingX,
                .y = around.y - kPanelPaddingY,
                .w = around.w + kPanelPaddingX + kPanelPaddingX,
                .h = around.h + kPanelPaddingY + kPanelPaddingY,
            },
            kPanelColor);
    }

    // A text on a panel.
    void label(const TextPlace &place, std::string content, glm::vec4 color) {
        panel(text(place, std::move(content), color));
    }

    // A text on a panel with an icon on its left.
    void iconLabel(const TextPlace &place, std::string content, glm::vec4 color,
                   std::span<const Rect> icon) {
        Rect around = text(place, std::move(content), color);
        const float room = kIconRoom * place.size;
        around.x -= room;
        around.w += room;
        panel(around);
        for (const Rect &part : icon) {
            quad(
                {
                    .x = around.x + (part.x * place.size),
                    .y = around.y + (part.y * place.size),
                    .w = part.w * place.size,
                    .h = part.h * place.size,
                },
                color);
        }
    }

    glm::vec2 centre() const { return viewSize * kHalf; }
    float scale() const { return pixelScale; }
    HudLayout take() { return std::move(layout); }

  private:
    glm::vec2 toPixels(glm::vec2 point) const { return offset + (point * pixelScale); }

    bool isInView(const Rect &rect) const {
        return rect.x >= 0.0f && rect.y >= 0.0f && rect.x + rect.w <= viewSize.x &&
               rect.y + rect.h <= viewSize.y;
    }

    void textInPixels(Text2d item) {
        addToBounds(textRect(textFont, item));
        layout.list.texts.push_back(std::move(item));
        ++items->textCount;
    }

    // Call it before the counts change: the first item starts the bounds.
    void addToBounds(const Rect &rect) {
        Rect &bounds = items->bounds;
        if (items->quadCount + items->textCount == 0) {
            bounds = rect;
            return;
        }
        const float right = std::max(bounds.x + bounds.w, rect.x + rect.w);
        const float bottom = std::max(bounds.y + bounds.h, rect.y + rect.h);
        bounds.x = std::min(bounds.x, rect.x);
        bounds.y = std::min(bounds.y, rect.y);
        bounds.w = right - bounds.x;
        bounds.h = bottom - bounds.y;
    }

    const Font &textFont;
    glm::vec2 viewSize;
    float pixelScale; // pixels per unit of the design space
    glm::vec2 offset; // of the design space in the view, in pixels
    HudLayout layout;
    HudItems *items = nullptr; // of the current element
};

// The pixel of `point` for the camera of `team`. Empty: the point is behind the near plane.
std::optional<glm::vec2> pixelOf(const HudView &view, const HudTeamView &team, glm::vec3 point) {
    const glm::vec4 seen = viewMatrix(team.camera) * glm::vec4(point, 1.0f); // it looks along -Z
    if (-seen.z < kNearPlane) {
        return std::nullopt;
    }
    const glm::vec4 clip = projectionMatrix(view.horizontalFov, view.width, view.height) * seen;
    return glm::vec2((1.0f + (clip.x / clip.w)) * kHalf * static_cast<float>(view.width),
                     (1.0f - (clip.y / clip.w)) * kHalf * static_cast<float>(view.height));
}

// The name of the player of `box` over its head, in the colour of its team.
void addNameMarker(LayoutBuilder &builder, const HudView &view, const HudTeamView &team,
                   const PlayerBox &box) {
    const glm::vec3 middle = (box.mins + box.maxs) * kHalf;
    const glm::vec3 anchor(middle.x, middle.y, box.maxs.z + kMarkerRise);
    if (const std::optional<glm::vec2> pixel = pixelOf(view, team, anchor)) {
        builder.marker(*pixel, playerName(view.state, box.slot), textColor(teamOf(box.slot)));
    }
}

// Over the head of each living teammate of the view slot. Walls do not hide a marker.
void addTeammateMarkers(LayoutBuilder &builder, const HudView &view, const HudTeamView &team) {
    builder.begin(HudElement::TeammateMarkers);
    const PlayerBoxes players = playerBoxes(team.previous, view.state, team.alpha, view.viewSlot);
    for (int index = 0; index < players.count; ++index) {
        const PlayerBox &box = players.boxes[static_cast<std::size_t>(index)];
        if (teamOf(box.slot) != teamOf(view.viewSlot)) {
            continue;
        }
        addNameMarker(builder, view, team, box);
    }
}

// True when no brush and no cloud is between the camera and the middle of the head box of the
// player of `box`.
bool seesHead(const MapData &map, const Camera &camera, const PlayerBox &box,
              const WorldState &state) {
    const HitVolumes volumes = hitVolumes(state.players[box.slot].crouched);
    const glm::vec3 head = box.mins - kPlayerMins + ((volumes.headMins + volumes.headMaxs) * kHalf);
    return !isCloudBetween(state, camera.eye, head) &&
           traceBox(map, camera.eye, head, glm::vec3(0.0f), glm::vec3(0.0f)).fraction >= 1.0f;
}

// Over the head of each living enemy of the view slot that the camera sees. A tag must not show an
// enemy through a wall (PLAN 14) or a cloud.
void addNameTags(LayoutBuilder &builder, const HudView &view, const HudTeamView &team,
                 const MapData &map) {
    builder.begin(HudElement::NameTags);
    const PlayerBoxes players = playerBoxes(team.previous, view.state, team.alpha, view.viewSlot);
    for (int index = 0; index < players.count; ++index) {
        const PlayerBox &box = players.boxes[static_cast<std::size_t>(index)];
        if (teamOf(box.slot) != teamOf(view.viewSlot) &&
            seesHead(map, team.camera, box, view.state)) {
            addNameMarker(builder, view, team, box);
        }
    }
}

// One row per teammate of the human, also for the one that the human watches.
void addTeamHealth(LayoutBuilder &builder, const WorldState &state, int humanSlot) {
    builder.begin(HudElement::TeamHealth);
    float down = 0.0f;
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        const PlayerState &player = state.players[static_cast<std::size_t>(slot)];
        if (slot == humanSlot || teamOf(slot) != teamOf(humanSlot) || !player.active) {
            continue;
        }
        Rect row = kTeamRow;
        TextPlace name = kTeamNamePlace;
        TextPlace health = kTeamHealthPlace;
        row.y += down;
        name.y += down;
        health.y += down;
        const glm::vec4 color = player.alive ? textColor(teamOf(slot)) : kDeadColor;
        builder.panel(row);
        builder.text(name, playerName(state, slot), color);
        builder.text(health, std::to_string(player.health), color);
        down += kTeamRowHeight;
    }
}

void addSpectatorLine(LayoutBuilder &builder, const WorldState &state, int viewSlot,
                      const HudTeamView &team) {
    builder.begin(HudElement::SpectatorLine);
    builder.label(kSpectatorPlace,
                  playerName(state, viewSlot) + "   " + std::string(team.nextPlayerKey) +
                      ": next player   " + std::string(team.fastForwardKey) + ": fast-forward",
                  kWhite);
}

void addCrosshair(LayoutBuilder &builder, const HudView &view) {
    builder.begin(HudElement::Crosshair);
    const glm::vec2 centre = builder.centre();
    const float gap = crosshairGap(currentSpread(view.state, view.viewSlot), view.horizontalFov,
                                   view.width, view.height);
    const float length = kCrosshairLength * builder.scale();
    // A whole number of pixels on each side of the centre line, so all lines are equally sharp.
    const float half = std::max(std::round(builder.scale()), 1.0f);
    const float thickness = 2.0f * half;
    const float outer = gap + length;
    builder.quadInPixels({.x = centre.x + gap, .y = centre.y - half, .w = length, .h = thickness},
                         kCrosshairColor);
    builder.quadInPixels({.x = centre.x - outer, .y = centre.y - half, .w = length, .h = thickness},
                         kCrosshairColor);
    builder.quadInPixels({.x = centre.x - half, .y = centre.y - outer, .w = thickness, .h = length},
                         kCrosshairColor);
    builder.quadInPixels({.x = centre.x - half, .y = centre.y + gap, .w = thickness, .h = length},
                         kCrosshairColor);
}

// Four diagonals of squares, between the lines of the crosshair.
void addHitMarker(LayoutBuilder &builder, HitZone zone) {
    builder.begin(HudElement::HitMarker);
    const glm::vec2 centre = builder.centre();
    const glm::vec4 color = zone == HitZone::Head ? kHeadHitColor : kWhite;
    const float side = std::max(std::round(kHitMarkerSquare * builder.scale()), 1.0f);
    for (int step = 0; step < kHitMarkerSteps; ++step) {
        const float inner = (kHitMarkerStart * builder.scale()) + (static_cast<float>(step) * side);
        const float outer = inner + side;
        for (const float x : {centre.x + inner, centre.x - outer}) {
            for (const float y : {centre.y + inner, centre.y - outer}) {
                builder.quadInPixels({.x = x, .y = y, .w = side, .h = side}, color);
            }
        }
    }
}

void addAmmo(LayoutBuilder &builder, const PlayerState &viewer) {
    builder.begin(HudElement::Ammo);
    const auto index = static_cast<std::size_t>(viewer.weaponSlot - kBaseSlot);
    std::string text = std::to_string(viewer.magazine[index]);
    if (viewer.reserve[index] != kInfiniteReserve) {
        text += " / " + std::to_string(viewer.reserve[index]);
    }
    builder.label(kAmmoPlace, std::move(text), kWhite);
}

// The seconds of `ticks`, 0 or more, rounded up.
int32_t wholeSeconds(int32_t ticks) {
    return (ticks / kTickRate) + (ticks % kTickRate > 0 ? 1 : 0);
}

// One icon per skill of `viewer`, which has a character: the glyph of the category in the colour of
// the skill, and the seconds until the skill is ready.
void addSkills(LayoutBuilder &builder, const PlayerState &viewer) {
    builder.begin(HudElement::Skills);
    const auto panelOf = [](std::size_t index) {
        Rect panel = kSkillPanel;
        panel.x += static_cast<float>(index) * kSkillStep;
        return panel;
    };
    for (std::size_t index = 0; index < std::size(kSkillIcons); ++index) {
        builder.quad(panelOf(index), kPanelColor);
    }
    for (std::size_t index = 0; index < std::size(kSkillIcons); ++index) {
        const SkillIcon &icon = kSkillIcons[index];
        const Rect panel = panelOf(index);
        const int32_t wait = viewer.cooldowns[static_cast<std::size_t>(icon.category)];
        const glm::vec4 color(skillTable()[skillOf(viewer, icon.category)].colour,
                              wait > 0 ? kWaitingAlpha : 1.0f);
        for (const Rect &part : icon.glyph) {
            builder.quad(
                {
                    .x = panel.x + (part.x * panel.w),
                    .y = panel.y + (part.y * panel.h),
                    .w = part.w * panel.w,
                    .h = part.h * panel.h,
                },
                color);
        }
        if (wait > 0) {
            builder.text(
                {
                    .x = panel.x + (panel.w * kHalf),
                    .y = panel.y + ((panel.h - kCooldownTextSize) * kHalf),
                    .size = kCooldownTextSize,
                    .align = kAlignCenter,
                },
                std::to_string(wholeSeconds(wait)), kWhite);
        }
    }
}

std::string timerText(const WorldState &state, const MatchConfig &config) {
    if (state.phase == MatchPhase::Freeze) {
        return clockText(config.freezeTicks - state.phaseTimer);
    }
    if (config.roundLimitTicks == 0) {
        return clockText(state.roundTimer);
    }
    return clockText(config.roundLimitTicks - state.roundTimer);
}

int livingPlayers(const WorldState &state, int team) {
    int count = 0;
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        const PlayerState &player = state.players[static_cast<std::size_t>(slot)];
        count += teamOf(slot) == team && player.active && player.alive ? 1 : 0;
    }
    return count;
}

void addZone(LayoutBuilder &builder, const WorldState &state, const MatchConfig &config) {
    builder.begin(HudElement::Zone);
    if (!state.zoneUnlocked) {
        builder.label(kZonePlace, "LOCKED " + clockText(config.zoneUnlockTicks - state.roundTimer),
                      kWhite);
    } else if (state.zoneHolder == kNone) {
        builder.label(kZonePlace, "OPEN", kWhite);
    } else {
        builder.label(kZonePlace, std::string(teamName(state.zoneHolder)),
                      textColor(state.zoneHolder));
    }
    for (int team = 0; team < kTeamCount; ++team) {
        const auto index = static_cast<std::size_t>(team);
        const int percent = 100 * state.zoneCounter[index] / config.zoneWinTicks;
        builder.label(kZoneCounterPlaces[index], std::to_string(percent) + "%", textColor(team));
    }
}

// The timer, the score, the living players and the zone.
void addRound(LayoutBuilder &builder, const WorldState &state, const MatchConfig &config) {
    builder.begin(HudElement::RoundTimer);
    builder.label(kTimerPlace, timerText(state, config), kWhite);

    builder.begin(HudElement::RoundScore);
    for (int team = 0; team < kTeamCount; ++team) {
        const auto index = static_cast<std::size_t>(team);
        builder.label(kScorePlaces[index], std::to_string(state.roundsWon[index]), textColor(team));
    }

    builder.begin(HudElement::AliveCount);
    for (int team = 0; team < kTeamCount; ++team) {
        builder.iconLabel(kAlivePlaces[static_cast<std::size_t>(team)],
                          std::to_string(livingPlayers(state, team)), textColor(team), kPlayerIcon);
    }

    if (config.zoneWinTicks > 0) {
        addZone(builder, state, config);
    }
}

std::string_view zoneSuffix(HitZone zone) {
    switch (zone) {
    case HitZone::Head:
        return " (head)";
    case HitZone::Body:
        return " (body)";
    case HitZone::Legs:
        return " (legs)";
    case HitZone::None:
        break;
    }
    return "";
}

void addKillFeed(LayoutBuilder &builder, const WorldState &state, const HudState &hud) {
    builder.begin(HudElement::KillFeed);
    TextPlace place = kFeedPlace;
    for (int index = 0; index < hud.feedCount; ++index) {
        const KillFeedRow &row = hud.feed[static_cast<std::size_t>(index)];
        if (row.killer == row.victim || row.killer == kNone) {
            builder.label(place, playerName(state, row.victim) + " died", kWhite);
        } else {
            builder.label(place,
                          playerName(state, row.killer) + " > " + playerName(state, row.victim) +
                              std::string(zoneSuffix(row.zone)),
                          textColor(teamOf(row.killer)));
        }
        place.y += kFeedRowHeight;
    }
}

void addBanner(LayoutBuilder &builder, RoundResult result) {
    builder.begin(HudElement::RoundBanner);
    if (result == RoundResult::Draw) {
        builder.label(kBannerPlace, "DRAW", kWhite);
        return;
    }
    const int team = result == RoundResult::TeamA ? 0 : 1;
    builder.label(kBannerPlace, std::string(teamName(team)) + " WINS THE ROUND", textColor(team));
}

void addScoreboard(LayoutBuilder &builder, const WorldState &state) {
    builder.begin(HudElement::Scoreboard);
    builder.quad(kScoreboardPanel, kPanelColor);
    if (state.phase == MatchPhase::MatchEnd) {
        // The score is never equal at the end of a match.
        const int winner = state.roundsWon[0] > state.roundsWon[1] ? 0 : 1;
        builder.text(kTitlePlace, std::string(teamName(winner)) + " WINS", textColor(winner));
    } else {
        builder.text(kTitlePlace, "SCOREBOARD", kWhite);
    }
    builder.text(kFinalScorePlace,
                 std::to_string(state.roundsWon[0]) + " : " + std::to_string(state.roundsWon[1]),
                 kWhite);

    float y = kNameColumn.y;
    const auto addRow = [&](std::array<std::string, 4> cells, glm::vec4 color) {
        std::size_t cell = 0;
        for (TextPlace place : {kNameColumn, kKillsColumn, kDeathsColumn, kStateColumn}) {
            place.y = y;
            builder.text(place, std::move(cells[cell]), color);
            ++cell;
        }
        y += kScoreRowHeight;
    };
    addRow({"PLAYER", "KILLS", "DEATHS", "STATE"}, kWhite);
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        if (slot == kMaxTeamSize) {
            y += kTeamGap;
        }
        const PlayerState &player = state.players[static_cast<std::size_t>(slot)];
        if (player.active) {
            addRow(
                {
                    playerName(state, slot),
                    std::to_string(player.kills),
                    std::to_string(player.deaths),
                    player.alive ? "ALIVE" : "DEAD",
                },
                textColor(teamOf(slot)));
        }
    }
}

// Lowers the timers by one tick. A row whose timer gets to 0 leaves.
void ageHud(HudState &hud) {
    hud.hitMarkerTicks = std::max(hud.hitMarkerTicks - 1, 0);
    int kept = 0;
    for (int index = 0; index < hud.feedCount; ++index) {
        KillFeedRow row = hud.feed[static_cast<std::size_t>(index)];
        --row.ticksLeft;
        if (row.ticksLeft > 0) {
            hud.feed[static_cast<std::size_t>(kept)] = row;
            ++kept;
        }
    }
    hud.feedCount = kept;
}

void addFeedRow(HudState &hud, const KillFeedRow &row) {
    if (hud.feedCount == kMaxKillFeedRows) {
        std::ranges::rotate(hud.feed, hud.feed.begin() + 1); // the oldest row goes last
        --hud.feedCount;
    }
    hud.feed[static_cast<std::size_t>(hud.feedCount)] = row;
    ++hud.feedCount;
}

} // namespace

void tickHud(HudState &hud, std::span<const GameEvent> events, int viewSlot) {
    ageHud(hud);
    if (hud.viewSlot != viewSlot) {
        hud.hitMarkerTicks = 0; // it belongs to the player of the old slot
        hud.viewSlot = viewSlot;
    }
    const auto viewer = static_cast<uint8_t>(viewSlot);
    for (const GameEvent &event : events) {
        if (event.type == EventType::Death) {
            addFeedRow(hud, {
                                .killer = event.other,
                                .victim = event.player,
                                .zone = event.zone,
                                .ticksLeft = kKillFeedTicks,
                            });
        } else if (event.type == EventType::Damage && event.other == viewer &&
                   event.player != viewer) {
            hud.hitMarkerTicks = kHitMarkerTicks;
            hud.hitMarkerZone = event.zone;
        }
    }
}

HudLayout hudLayout(const HudView &view, const HudState &hud, const Font &font) {
    LayoutBuilder builder(font, view.width, view.height);
    const WorldState &state = view.state;
    if (view.scoreboardOn || state.phase == MatchPhase::MatchEnd) {
        addScoreboard(builder, state);
        return builder.take();
    }

    const PlayerState &viewer = state.players[static_cast<std::size_t>(view.viewSlot)];
    if (view.team) {
        addTeammateMarkers(builder, view, *view.team); // first, so the panels cover them
        if (view.team->map != nullptr) {
            addNameTags(builder, view, *view.team, *view.team->map);
        }
    }
    if (viewer.alive) {
        addCrosshair(builder, view);
        addAmmo(builder, viewer);
        if (viewer.shield > 0) {
            builder.begin(HudElement::Shield);
            builder.iconLabel(kShieldPlace, std::to_string(viewer.shield), kWhite, kShieldIcon);
        }
        if (view.config.skillsOn && viewer.character != kNone) {
            addSkills(builder, viewer);
        }
    }
    if (hud.hitMarkerTicks > 0) {
        addHitMarker(builder, hud.hitMarkerZone);
    }
    builder.begin(HudElement::Health);
    builder.iconLabel(kHealthPlace, std::to_string(viewer.health), kWhite, kHealthIcon);
    if (view.team) {
        addTeamHealth(builder, state, view.team->humanSlot);
        if (view.viewSlot != view.team->humanSlot && viewer.alive) {
            addSpectatorLine(builder, state, view.viewSlot, *view.team);
        }
    }
    if (!view.config.solo) {
        addRound(builder, state, view.config);
    }
    if (hud.feedCount > 0) {
        addKillFeed(builder, state, hud);
    }
    if (state.phase == MatchPhase::RoundEnd && state.lastResult != RoundResult::None) {
        addBanner(builder, state.lastResult);
    }
    return builder.take();
}

float crosshairGap(float spread, float horizontalFov, int width, int height) {
    // The first element of the projection is 1 / tan of half the horizontal angle in use.
    return spread * projectionMatrix(horizontalFov, width, height)[0][0] *
           (static_cast<float>(width) * kHalf);
}

std::string clockText(int32_t ticks) {
    constexpr int32_t kSecondsPerMinute = 60;
    constexpr int32_t kTwoDigits = 10;
    const int32_t seconds = wholeSeconds(std::max(ticks, 0));
    const int32_t rest = seconds % kSecondsPerMinute;
    return std::to_string(seconds / kSecondsPerMinute) + (rest < kTwoDigits ? ":0" : ":") +
           std::to_string(rest);
}

std::string playerName(int slot) { return "Player " + std::to_string(slot + 1); }

std::string playerName(const WorldState &state, int slot) {
    const std::span<const CharacterRow> characters = characterTable();
    const uint8_t character = state.players[static_cast<std::size_t>(slot)].character;
    return character < characters.size() ? std::string(characters[character].codeName)
                                         : playerName(slot);
}

void drawHud(Renderer &renderer, const HudLayout &layout, int width, int height) {
    renderer.draw2d(layout.list, width, height);
}

} // namespace p341
