#pragma once

#include "map/map.h"
#include "render/camera.h"
#include "render/draw2d.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/world_state.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace p341 {

class Renderer;

// The HUD, the round-end banner, the scoreboard and the team display (PLAN 10). `hudLayout` turns a
// state into quads and texts. Only `drawHud` needs a window.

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
    TeammateMarkers,
    TeamHealth,
    SpectatorLine,
    Shield,
    Skills,
    NameTags,
};
inline constexpr int kHudElementCount = 17;

inline constexpr int kMaxKillFeedRows = 5;                // [tune]
inline constexpr int32_t kKillFeedTicks = 5 * kTickRate;  // [tune], of one row
inline constexpr int32_t kHitMarkerTicks = kTickRate / 5; // [tune]
// The units from the top of the player box to the marker of a teammate or the tag of an enemy.
inline constexpr float kMarkerRise = 8.0f; // [tune]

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
    int viewSlot = -1;                     // of the last call of tickHud
};

// Ages `hud` by one tick, then reads the events of that tick. Call it once after each tick. A new
// `viewSlot` ends the hit marker of the old one.
void tickHud(HudState &hud, std::span<const GameEvent> events, int viewSlot);

// What the team display needs over the state of the HudView.
struct HudTeamView {
    int humanSlot;
    const WorldState &previous;   // the state before `HudView::state`
    float alpha;                  // of the frame, 0 to 1
    Camera camera;                // of the frame
    const MapData *map = nullptr; // for the line of sight to an enemy. Null: no name tags
    // The names of the fire key and the jump key, for the spectator line.
    std::string_view nextPlayerKey = "Left mouse";
    std::string_view fastForwardKey = "Space";
};

// What the HUD shows. It is valid for one call of hudLayout.
struct HudView {
    const WorldState &state;
    const MatchConfig &config;
    int viewSlot;
    int width; // of the view in pixels, above 0
    int height;
    float horizontalFov; // degrees at 16:9, as `projectionMatrix` takes it
    bool scoreboardOn =
        false; // the scoreboard key is held. The scoreboard hides the rest of the HUD
    // Empty: no markers, no name tags, no health list, no spectator line.
    std::optional<HudTeamView> team = std::nullopt;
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

// Everything that the HUD shows of `view`. The weapon values are those of the weapon in hand, which
// during a switch is still the old one.
HudLayout hudLayout(const HudView &view, const HudState &hud, const Font &font);

// The radius in pixels of the disc that a shot with `spread` can hit (PLAN 8), for the horizontal
// angle that this window shape gives.
float crosshairGap(float spread, float horizontalFov, int width, int height);

// The seconds of `ticks`, rounded up, as m:ss. A negative number counts as 0.
std::string clockText(int32_t ticks);

// "Player 1" for slot 0: the name of a player with no character (decision 132).
std::string playerName(int slot);

// The code name of the character of the player.
std::string playerName(const WorldState &state, int slot);

// Draws the layout over the frame of the last Renderer::draw.
void drawHud(Renderer &renderer, const HudLayout &layout, int width, int height);

} // namespace p341
