#pragma once

// Helpers for the tests of T29: the IDs of the tables, players with characters and running effects,
// the boxes of a model row, a SkillUse event, and a HUD layout with the map. The maps, the model
// helpers, the HUD helpers, the sound helpers, the team view and the skill helpers come from the
// locked folders of T06, T14, T15, T16, T24 and T28.
//
// "Rules for the tests" of plan.md: the tests loop over the tables, find Bolt and Mast by code name
// and read each value of a row from the row.

// First, so that the missing header of T29 is the first error of a program without the code.
#include "sim/model_box.h"

#include <doctest/doctest.h>

#include "map/map.h"
#include "render/camera.h"
#include "render/effects.h"
#include "render/models.h"
#include "sim/character.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/skill.h"
#include "sim/trace.h"
#include "sim/weapon.h"
#include "sim/world_state.h"
#include "ui/hud.h"

#include "acceptance/T14-combat-visuals/visuals.h"
#include "acceptance/T15-hud/huds.h"
#include "acceptance/T24-spectating-and-team-display/team_view.h"
#include "acceptance/T28-skill-system/skills.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace looks {

inline constexpr int kViewer = 0;
inline constexpr int kEnemy = 5;

// The `pos` and the `pos2` of a SkillUse event that a test makes itself.
inline constexpr glm::vec3 kFrom{100.0f, -40.0f, 60.0f};
inline constexpr glm::vec3 kTo{340.0f, 200.0f, 20.0f};

// --- The tables ----------------------------------------------------------------------------------

inline std::vector<std::uint8_t> idsUpTo(std::size_t size) {
    REQUIRE(size > 0U);
    REQUIRE(size < static_cast<std::size_t>(p341::kNone));
    std::vector<std::uint8_t> ids;
    for (std::size_t id = 0; id < size; ++id) {
        ids.push_back(static_cast<std::uint8_t>(id));
    }
    return ids;
}

inline std::vector<std::uint8_t> characterIds() { return idsUpTo(p341::characterTable().size()); }
inline std::vector<std::uint8_t> skillIds() { return idsUpTo(p341::skillTable().size()); }
inline std::vector<std::uint8_t> weaponIds() { return idsUpTo(p341::weaponTable().size()); }

// The skill IDs that have no row.
inline std::vector<std::uint8_t> unknownSkills() {
    return {static_cast<std::uint8_t>(p341::skillTable().size()), p341::kNone};
}

inline std::string nameOfCharacter(std::uint8_t character) {
    return character == p341::kNone ? "no character"
                                    : std::string(skills::characterRow(character).codeName);
}

inline const char *name(p341::EffectKind kind) {
    switch (kind) {
    case p341::EffectKind::AreaVolume:
        return "AreaVolume";
    case p341::EffectKind::Burst:
        return "Burst";
    case p341::EffectKind::Beam:
        return "Beam";
    case p341::EffectKind::Tint:
        return "Tint";
    }
    return "?";
}

inline p341::TimedEffect effectOf(std::uint8_t skill, std::int32_t ticks) {
    p341::TimedEffect effect;
    effect.ticksLeft = ticks;
    effect.skill = skill;
    return effect;
}

inline p341::GameEvent skillUse(std::uint8_t skill, glm::vec3 pos, glm::vec3 pos2, int user = 0) {
    p341::GameEvent event;
    event.type = p341::EventType::SkillUse;
    event.player = static_cast<std::uint8_t>(user);
    event.param = skill;
    event.pos = pos;
    event.pos2 = pos2;
    return event;
}

// --- Players -------------------------------------------------------------------------------------

// Five players per team after `load`, none with a character.
inline p341::WorldState tenPlayers() { return huds::loadedState(huds::matchConfig()); }

// The tick from which the legs of `slot` swing the most, over one walk cycle.
inline std::uint64_t swingTick(p341::WorldState state, int slot) {
    std::uint64_t best = 0;
    float largest = 0.0f;
    for (std::int32_t i = 0; i < p341::kStrideTicks; ++i) {
        state.tick = static_cast<std::uint64_t>(i);
        const float swing = std::abs(p341::legSwing(state, slot));
        if (swing > largest) {
            largest = swing;
            best = state.tick;
        }
    }
    REQUIRE(largest > 0.0f);
    return best;
}

// --- Boxes ---------------------------------------------------------------------------------------

inline std::string text(const p341::ModelBox &box) {
    return visuals::text(box.mins) + " to " + visuals::text(box.maxs);
}

inline bool isBox(const p341::ModelBox &box) { return glm::all(glm::lessThan(box.mins, box.maxs)); }

// The two lists hold the same boxes, in any order.
template <typename Boxes> bool sameBoxes(const Boxes &a, const Boxes &b) {
    const auto isIn = [](const Boxes &list, const p341::ModelBox &box) {
        return std::any_of(list.begin(), list.end(), [&box](const p341::ModelBox &other) {
            return box.mins == other.mins && box.maxs == other.maxs;
        });
    };
    return a.size() == b.size() &&
           std::all_of(a.begin(), a.end(), [&](const auto &box) { return isIn(b, box); }) &&
           std::all_of(b.begin(), b.end(), [&](const auto &box) { return isIn(a, box); });
}

// "" when the first `count` of `parts` are the boxes of `expected`, in any order, each given by its
// 8 corners. Else what is wrong.
template <typename Parts>
std::string boxErrors(const Parts &parts, int count,
                      const std::vector<visuals::Corners> &expected) {
    if (count != static_cast<int>(expected.size())) {
        return std::to_string(count) + " boxes and not " + std::to_string(expected.size());
    }
    std::vector<bool> isUsed(expected.size(), false);
    for (int i = 0; i < count; ++i) {
        const visuals::Corners corners = visuals::cornersOf(parts[static_cast<std::size_t>(i)]);
        std::size_t match = 0;
        while (match < expected.size() &&
               (isUsed[match] || !visuals::samePoints(corners, expected[match]))) {
            ++match;
        }
        if (match == expected.size()) {
            return "box " + std::to_string(i) + " from " + visuals::text(visuals::lowest(corners)) +
                   " to " + visuals::text(visuals::highest(corners)) + " is not in the row";
        }
        isUsed[match] = true;
    }
    return "";
}

// --- The HUD -------------------------------------------------------------------------------------

// The layout as `app` asks for it: with the team view and the map.
inline p341::HudLayout layoutOf(const teamview::Frame &frame, const p341::MapData *map,
                                huds::Size size) {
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
                                  .camera = frame.camera,
                                  .map = map},
    };
    return p341::hudLayout(view, frame.hud, huds::font());
}

// A Playing frame with skills on, in which every player has `character`.
inline teamview::Frame skillFrame(std::uint8_t character, int teamSize = p341::kMaxTeamSize) {
    teamview::Frame frame = teamview::playingFrame(teamSize);
    frame.config.skillsOn = true;
    for (p341::PlayerState &player : frame.state.players) {
        player.character = character;
    }
    return frame;
}

} // namespace looks
