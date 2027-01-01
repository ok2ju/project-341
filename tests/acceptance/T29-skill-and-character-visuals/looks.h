#pragma once

// Helpers for the tests of T29: the IDs of the tables, players with characters and running effects,
// a SkillUse event, and a HUD layout with the map. The maps, the model helpers, the HUD helpers,
// the sound helpers, the team view and the skill helpers come from the locked folders of T06, T14,
// T15, T16, T24 and T28.
//
// "Rules for the tests" of plan.md: the tests loop over the tables, find Bolt and Mast by code name
// and read each value of a row from the row.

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
