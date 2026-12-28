#pragma once

#include "render/draw2d.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/world_state.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>

namespace p341 {

class Renderer;

// The HUD, the round-end banner and the match-end scoreboard (PLAN 10). `hudLayout` turns a state
// into quads and texts. Only `drawHud` needs a window.

enum class HudElement : uint8_t {
    Crosshair,
    HitMarker,
    Health,
    Ammo,
    RoundTimer,
    RoundScore,
    AliveCount,
    Zone,
    KillFeed,
    RoundBanner,
    Scoreboard,
};
inline constexpr int kHudElementCount = 11;

inline constexpr int kMaxKillFeedRows = 5;                // [tune]
inline constexpr int32_t kKillFeedTicks = 5 * kTickRate;  // [tune], of one row
inline constexpr int32_t kHitMarkerTicks = kTickRate / 5; // [tune]

struct KillFeedRow {
    uint8_t killer = kNone;
    uint8_t victim = kNone;
    HitZone zone = HitZone::None;
    int32_t ticksLeft = 0;
};

// What the HUD remembers of past events.
struct HudState {
    std::array<KillFeedRow, kMaxKillFeedRows>
        feed{}; // the first `feedCount` are used, oldest first
    int feedCount = 0;
    int32_t hitMarkerTicks = 0;            // above 0: the hit marker shows
    HitZone hitMarkerZone = HitZone::None; // of the last hit
};

// Ages `hud` by one tick, then reads the events of that tick. Call it once after each tick.
void tickHud(HudState &hud, std::span<const GameEvent> events, int viewSlot);

// What the HUD shows. It is valid for one call of hudLayout.
struct HudView {
    const WorldState &state;
    const MatchConfig &config;
    int viewSlot;
    int width; // of the view in pixels, above 0
    int height;
    float horizontalFov; // degrees at 16:9, as `projectionMatrix` takes it
};

// The items of one element in the list of a HudLayout. With both counts 0 it is not shown.
struct HudItems {
    int firstQuad = 0;
    int quadCount = 0;
    int firstText = 0;
    int textCount = 0;
    Rect bounds; // the smallest Rect around those quads and the `textRect` of those texts
};

struct HudLayout {
    DrawList2d list;
    std::array<HudItems, kHudElementCount> elements{}; // the index is the value of HudElement
};

// Everything that the HUD shows of `view`. The weapon values are those of the base weapon until T26
// adds the weapon in hand.
HudLayout hudLayout(const HudView &view, const HudState &hud, const Font &font);

// The radius in pixels of the disc that a shot with `spread` can hit (PLAN 8), for the horizontal
// angle that this window shape gives.
float crosshairGap(float spread, float horizontalFov, int width, int height);

// The seconds of `ticks`, rounded up, as m:ss. A negative number counts as 0.
std::string clockText(int32_t ticks);

// "Player 1" for slot 0 (decision 132).
std::string playerName(int slot);

// Draws the layout over the frame of the last Renderer::draw.
void drawHud(Renderer &renderer, const HudLayout &layout, int width, int height);

} // namespace p341
