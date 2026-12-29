#pragma once

// Helpers for the tests of T24: the fake clock, a HudView with its team view, a camera, a teammate
// whose marker stands on a chosen place of the screen, and the place of a point on the screen as
// PLAN 4 and 5 give it. The font, the states, the items of an element and the checks "on screen",
// "ranges" and "bounds" come from the folder of T15 (plan.md, "Invalidates").

#include <doctest/doctest.h>

// The new header of plan.md stands first. Until ship step 1 it is the first compiler error of each
// file of this folder.
#include "app/spectator.h"

#include "render/camera.h"
#include "render/draw2d.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/world_state.h"
#include "ui/hud.h"

#include "acceptance/T08-world-rendering-and-camera/scene.h"
#include "acceptance/T15-hud/huds.h"

#include <glm/glm.hpp>

#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace teamview {

inline constexpr int kHuman = 0; // the human of a match (ADR 7)

// --- The fake clock ------------------------------------------------------------------------------

// The fake clock of T02: frame `frame` is at round(frame × 1e9 / fps) ns. `fps` frames are exactly
// one second, from any frame on.
inline std::int64_t frameTimeNs(int frame, int fps) {
    return std::llround(static_cast<double>(frame) * 1e9 / static_cast<double>(fps));
}

// --- The camera ----------------------------------------------------------------------------------

// The camera at the eyes of a player that stands at `origin`.
inline p341::Camera cameraAt(glm::vec3 origin, float yaw = 0.0f, float pitch = 0.0f) {
    return {.eye = origin + glm::vec3(0.0f, 0.0f, p341::kEyeHeight), .yaw = yaw, .pitch = pitch};
}

// A point in front of a camera: `depth` units along the view, then to the right and up.
struct Offset {
    float depth;
    float right = 0.0f;
    float up = 0.0f;
};

inline glm::vec3 upOf(const p341::Camera &camera) {
    return glm::cross(scene::rightOf(camera.yaw), scene::forwardOf(camera.yaw, camera.pitch));
}

inline glm::vec3 pointAt(const p341::Camera &camera, Offset offset) {
    return camera.eye + scene::forwardOf(camera.yaw, camera.pitch) * offset.depth +
           scene::rightOf(camera.yaw) * offset.right + upOf(camera) * offset.up;
}

// The size of the view at depth 1, from its middle to its right edge and to its top edge (PLAN 4:
// `horizontalFov` at 16:9, and every window shape keeps the vertical angle).
inline glm::vec2 halfView(huds::Size size, float horizontalFov) {
    const float halfHeight = std::tan(glm::radians(horizontalFov) / 2.0f) * 9.0f / 16.0f;
    return {halfHeight * static_cast<float>(size.width) / static_cast<float>(size.height),
            halfHeight};
}

// The pixel of a point in front of the camera. It is computed from the view vectors of PLAN 5 and
// not with `viewMatrix` and `projectionMatrix`, so an error in their use shows.
inline glm::vec2 pixelOf(const p341::Camera &camera, glm::vec3 point, huds::Size size,
                         float horizontalFov = p341::kDefaultHorizontalFov) {
    const glm::vec3 way = point - camera.eye;
    const float depth = glm::dot(way, scene::forwardOf(camera.yaw, camera.pitch));
    REQUIRE(depth > 0.0f);
    const glm::vec2 half = halfView(size, horizontalFov) * depth;
    const glm::vec2 centre = huds::centreOf(size);
    return {centre.x * (1.0f + glm::dot(way, scene::rightOf(camera.yaw)) / half.x),
            centre.y * (1.0f - glm::dot(way, upOf(camera)) / half.y)}; // Y grows down
}

// --- Markers -------------------------------------------------------------------------------------

// The anchor of the marker of a player at `origin`: `kMarkerRise` over the middle of the top of its
// box.
inline glm::vec3 anchorOf(glm::vec3 origin, bool isCrouched) {
    return origin + glm::vec3(0.0f, 0.0f, p341::playerMaxs(isCrouched).z + p341::kMarkerRise);
}

// Puts the player of `slot` where the anchor of its marker is `anchor`.
inline void putUnder(p341::WorldState &state, int slot, glm::vec3 anchor) {
    p341::PlayerState &player = scene::playerOf(state, slot);
    player.origin = anchor - anchorOf(glm::vec3(0.0f), player.crouched);
}

// Puts the living teammates of `viewSlot` side by side in front of `camera`, with their markers in
// the upper half of the view, clear of each other.
inline void lineUpTeam(p341::WorldState &state, int viewSlot, const p341::Camera &camera) {
    const int first = p341::teamOf(viewSlot) * p341::kMaxTeamSize;
    for (int index = 0; index < p341::kMaxTeamSize; ++index) {
        if (first + index != viewSlot) {
            const float right = 150.0f * static_cast<float>(index - 2);
            putUnder(state, first + index,
                     pointAt(camera, {.depth = 600.0f, .right = right, .up = 60.0f}));
        }
    }
}

// --- The layout ----------------------------------------------------------------------------------

// What a test shows. `previous` is empty when the players did not move since the last tick.
struct Frame {
    p341::MatchConfig config;
    p341::WorldState state;
    int viewSlot = kHuman;
    p341::Camera camera{};
    int humanSlot = kHuman;
    std::optional<p341::WorldState> previous = {};
    float alpha = 1.0f;
    float horizontalFov = p341::kDefaultHorizontalFov;
    p341::HudState hud = {};
    bool scoreboardOn = false;
};

// The layout as `app` asks for it: with the team view.
inline p341::HudLayout layoutOf(const Frame &frame, huds::Size size) {
    const p341::WorldState &previous = frame.previous ? *frame.previous : frame.state;
    const p341::HudView view{
        .state = frame.state,
        .config = frame.config,
        .viewSlot = frame.viewSlot,
        .width = size.width,
        .height = size.height,
        .horizontalFov = frame.horizontalFov,
        .scoreboardOn = frame.scoreboardOn,
        .team = p341::HudTeamView{.humanSlot = frame.humanSlot,
                                  .previous = previous,
                                  .alpha = frame.alpha,
                                  .camera = frame.camera},
    };
    return p341::hudLayout(view, frame.hud, huds::font());
}

// The same frame with `team` empty.
inline p341::HudLayout layoutWithoutTeam(const Frame &frame, huds::Size size) {
    const p341::HudView view{
        .state = frame.state,
        .config = frame.config,
        .viewSlot = frame.viewSlot,
        .width = size.width,
        .height = size.height,
        .horizontalFov = frame.horizontalFov,
        .scoreboardOn = frame.scoreboardOn,
    };
    return p341::hudLayout(view, frame.hud, huds::font());
}

// --- States --------------------------------------------------------------------------------------

// The first Playing tick of a 5v5 round with the limits of a real match, or with `teamSize`
// players per team.
inline Frame playingFrame(int teamSize = p341::kMaxTeamSize) {
    p341::MatchConfig config = huds::matchConfig();
    config.teamSize = teamSize;
    Frame frame{.config = config, .state = huds::loadedState(config)};
    frame.state.phase = p341::MatchPhase::Playing;
    frame.state.phaseTimer = 1;
    frame.state.roundTimer = 1;
    return frame;
}

inline void setDead(p341::WorldState &state, int slot) {
    p341::PlayerState &player = scene::playerOf(state, slot);
    player.alive = false;
    player.health = 0;
}

inline std::string text(const p341::Quad2d &quad) {
    return huds::text(quad.rect) + " " + scene::text(glm::vec3(quad.color)) + " " +
           movement::num(quad.color.a);
}

inline std::string text(const p341::Text2d &item) {
    return "\"" + item.text + "\" (" + movement::num(item.pos.x) + ", " +
           movement::num(item.pos.y) + ") " + movement::num(item.size) + " " +
           scene::text(glm::vec3(item.color)) + " " + movement::num(item.color.a);
}

// Every item of `element` as text, with its place, its size and its colour.
inline std::string itemsAsText(const p341::HudLayout &layout, p341::HudElement element) {
    std::string lines;
    for (const p341::Quad2d &quad : huds::quadItems(layout, element)) {
        lines += text(quad) + "\n";
    }
    for (const p341::Text2d &item : huds::textItems(layout, element)) {
        lines += text(item) + "\n";
    }
    return lines;
}

} // namespace teamview
