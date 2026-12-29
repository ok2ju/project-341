#pragma once

// Helpers for the tests of T28: the six skills by character and category, a room with three players
// per team, one use of a skill, and the cooldowns, the effects and the areas of the state. The
// maps, the player helpers, the round helpers, the shot helpers, the weapon helpers and the loadout
// helpers come from the locked folders of T06, T07, T10, T12, T13 and T26.
//
// "Rules for the tests" of plan.md: a character is found by its code name and a skill by its
// `CharacterRow`, and each value of a row is read from the row.

// First, so that the missing header of T28 is the first error of a program without the code.
#include "sim/skill.h"

#include <doctest/doctest.h>

#include "map/map.h"
#include "sim/character.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/view.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "acceptance/T06-player-movement/fixture_maps.h"
#include "acceptance/T07-player-collision/players.h"
#include "acceptance/T10-teams-spawns-and-rounds/rounds.h"
#include "acceptance/T12-base-weapon-and-damage/shots.h"
#include "acceptance/T13-spread-recoil-and-reload/weapons.h"
#include "acceptance/T26-characters-and-loadout/loadout.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

namespace skills {

using loadout::bolt;
using loadout::mast;

// The slots. Three players per team are active.
inline constexpr int kUser = 0;
using players::kEnemy;     // 5
using players::kTeammate;  // 1
using shots::kSecondEnemy; // 6
inline constexpr int kSecondTeammate = 2;
inline constexpr int kThirdEnemy = 7;
inline constexpr int kTeamSize = 3;
inline constexpr std::array<int, 6> kActiveSlots{kUser,  kTeammate,    kSecondTeammate,
                                                 kEnemy, kSecondEnemy, kThirdEnemy};

// Knockback aims at the origin of the enemy raised by this much (PLAN 14). It is no [tune] value.
inline constexpr glm::vec3 kKnockbackRaise{0.0f, 0.0f, 24.0f};

// --- The tables ----------------------------------------------------------------------------------

inline constexpr std::array<p341::SkillCategory, p341::kSkillsPerCharacter> kCategories{
    p341::SkillCategory::Movement, p341::SkillCategory::Control, p341::SkillCategory::Protect};

inline constexpr std::uint16_t kAllSkillButtons =
    p341::kButtonSkillMovement | p341::kButtonSkillControl | p341::kButtonSkillProtect;

inline std::uint16_t buttonOf(p341::SkillCategory category) {
    switch (category) {
    case p341::SkillCategory::Movement:
        return p341::kButtonSkillMovement;
    case p341::SkillCategory::Control:
        return p341::kButtonSkillControl;
    case p341::SkillCategory::Protect:
        return p341::kButtonSkillProtect;
    }
    return 0;
}

inline p341::CharacterRow characterRow(std::uint8_t character) {
    REQUIRE(static_cast<std::size_t>(character) < p341::characterTable().size());
    return p341::characterTable()[character];
}

// The skill ID in the column of `category`.
inline std::uint8_t columnOf(const p341::CharacterRow &row, p341::SkillCategory category) {
    switch (category) {
    case p341::SkillCategory::Movement:
        return row.movementSkill;
    case p341::SkillCategory::Control:
        return row.controlSkill;
    case p341::SkillCategory::Protect:
        return row.protectSkill;
    }
    return p341::kNone;
}

inline p341::SkillRow skillRow(std::uint8_t skill) {
    REQUIRE(static_cast<std::size_t>(skill) < p341::skillTable().size());
    return p341::skillTable()[skill];
}

struct Skill {
    std::string name;
    std::uint8_t character;
    p341::SkillCategory category;

    std::uint8_t id() const { return columnOf(characterRow(character), category); }
    p341::SkillRow row() const { return skillRow(id()); }
    std::uint16_t button() const { return buttonOf(category); }
    std::size_t index() const { return static_cast<std::size_t>(category); } // in `cooldowns`
};

inline Skill dash() { return {"Dash", bolt(), p341::SkillCategory::Movement}; }
inline Skill slowField() { return {"Slow field", bolt(), p341::SkillCategory::Control}; }
inline Skill guard() { return {"Guard", bolt(), p341::SkillCategory::Protect}; }
inline Skill floatSkill() { return {"Float", mast(), p341::SkillCategory::Movement}; }
inline Skill shove() { return {"Shove", mast(), p341::SkillCategory::Control}; }
inline Skill mend() { return {"Mend", mast(), p341::SkillCategory::Protect}; }

inline std::vector<Skill> allSkills() {
    return {dash(), slowField(), guard(), floatSkill(), shove(), mend()};
}

// --- State ---------------------------------------------------------------------------------------

// The two fields of a TimedEffect.
struct Running {
    std::int32_t ticks = 0;
    int skill = p341::kNone;

    bool operator==(const Running &) const = default;
};

inline constexpr Running kNotRunning{};

inline std::ostream &operator<<(std::ostream &out, const Running &effect) {
    return out << effect.ticks << " ticks of skill " << effect.skill;
}

inline Running running(const p341::TimedEffect &effect) { return {effect.ticksLeft, effect.skill}; }

inline p341::TimedEffect effectOf(const Skill &skill, std::int32_t ticks) {
    p341::TimedEffect effect;
    effect.ticksLeft = ticks;
    effect.skill = skill.id();
    return effect;
}

inline std::int32_t cooldownOf(const p341::World &world, const Skill &skill, int slot = kUser) {
    return players::playerOf(world, slot).cooldowns[skill.index()];
}

inline p341::Area areaOf(glm::vec3 origin, int owner, std::int32_t ticks) {
    p341::Area area;
    area.origin = origin;
    area.ticksLeft = ticks;
    area.owner = static_cast<std::uint8_t>(owner);
    area.skill = slowField().id();
    return area;
}

template <typename Change> void editState(p341::World &world, Change change) {
    p341::WorldState state = world.state();
    change(state);
    world.restoreState(state);
}

// `areas` in the first places of the array and every other place free.
inline void setAreas(p341::World &world, const std::vector<p341::Area> &areas) {
    editState(world, [&areas](p341::WorldState &state) {
        state.areas = {};
        for (std::size_t i = 0; i < areas.size(); ++i) {
            state.areas[i] = areas[i];
        }
    });
}

inline int activeAreas(const p341::World &world) {
    int count = 0;
    for (const p341::Area &area : world.state().areas) {
        count += area.ticksLeft > 0 ? 1 : 0;
    }
    return count;
}

// True when nothing but the stored buttons of `slot` differs.
inline bool sameButButtons(p341::WorldState a, const p341::WorldState &b, int slot = kUser) {
    const auto index = static_cast<std::size_t>(slot);
    a.players[index].lastButtons = b.players[index].lastButtons;
    return rounds::sameBytes(a, b);
}

// --- The world -----------------------------------------------------------------------------------

// The room of flat.map (2048 x 2048 x 512, floor at Z 0) with three spawn points per side and
// `brushes`.
inline p341::MapData arena(const std::string &brushes = "") {
    std::string spawns;
    for (int i = 0; i < kTeamSize; ++i) {
        const float y = 64.0f * static_cast<float>(i);
        spawns += movement::spawn({-512.0f, y, 24.0f}, 0.0f, 0) +
                  movement::spawn({512.0f, y, 24.0f}, 180.0f, 1);
    }
    return movement::parsed(movement::entity("worldspawn", "", movement::roomBrushes() + brushes) +
                            spawns);
}

// `arena` with one wall: X 0 to 16, Y -64 to 64, Z 0 to 128.
inline p341::MapData wallArena() {
    return arena(movement::box({0.0f, -64.0f, 0.0f}, {16.0f, 64.0f, 128.0f}, "wall"));
}

// `arena` with one low wall: X `x` to `x` + 10, Y -64 to 64, Z 0 to 40. Its top is above the origin
// and below the eye of a player that stands on the floor.
inline p341::MapData lowWallArena(float x) {
    return arena(movement::box({x, -64.0f, 0.0f}, {x + 10.0f, 64.0f, 40.0f}, "wall"));
}

// Three players per team, skills on, and one character for each team.
inline p341::MatchConfig skillConfig(std::uint8_t teamA, std::uint8_t teamB = p341::kNone) {
    p341::MatchConfig config = p341::neutralMatchConfig();
    config.teamSize = kTeamSize;
    config.skillsOn = true;
    for (int slot = 0; slot < p341::kMaxPlayers; ++slot) {
        config.characters[slot] = p341::teamOf(slot) == rounds::kTeamA ? teamA : teamB;
    }
    return config;
}

// Where `stage` puts the players: the user looks along +X (yaw 0) at the enemy and at the teammate
// behind it, and the other three stand far behind the user. So every skill finds its target with
// the level view, and none does with the view along +Y.
inline constexpr glm::vec3 kUserSpot{-128.0f, 0.0f, 24.0f};
inline constexpr glm::vec3 kEnemySpot{0.0f, 0.0f, 24.0f};
inline constexpr glm::vec3 kTeammateSpot{128.0f, 0.0f, 24.0f};
inline constexpr float kAwayYaw = 90.0f;

// The two places of `lowWallArena` between a user at `kUserSpot` and a target at `kTeammateSpot`.
// The ray from the eye of the user to the origin of the target passes over the near wall, where a
// ray from the origin of the user hits. It hits the far wall, where a ray to the eye of the target
// passes.
inline constexpr float kLowWallNearUser = -100.0f;
inline constexpr float kLowWallNearTarget = 90.0f;

// Puts every player at rest on its place, `lift` above the floor.
inline void stage(p341::World &world, float lift = 0.0f) {
    const std::array<std::pair<int, glm::vec3>, 6> spots{{
        {kUser, kUserSpot},
        {kEnemy, kEnemySpot},
        {kTeammate, kTeammateSpot},
        {kSecondTeammate, {-900.0f, -300.0f, 24.0f}},
        {kSecondEnemy, {-900.0f, 300.0f, 24.0f}},
        {kThirdEnemy, {-900.0f, 600.0f, 24.0f}},
    }};
    for (const auto &[slot, spot] : spots) {
        players::place(world, slot, spot + glm::vec3(0.0f, 0.0f, lift), lift == 0.0f);
    }
}

// A staged world in Playing.
struct SkillWorld {
    p341::MapData map;
    p341::World world;

    explicit SkillWorld(const p341::MatchConfig &config, p341::MapData newMap = arena())
        : map(std::move(newMap)) {
        shots::startPlaying(world, map, config);
        stage(world);
    }
    explicit SkillWorld(const Skill &skill) : SkillWorld(skillConfig(skill.character)) {}

    // The world points at `map`.
    SkillWorld(const SkillWorld &) = delete;
    SkillWorld &operator=(const SkillWorld &) = delete;
};

// --- Commands ------------------------------------------------------------------------------------

inline p341::UserCmd viewCmd(float yaw, float pitch, std::uint16_t buttons = 0) {
    p341::UserCmd cmd{};
    cmd.yaw = yaw;
    cmd.pitch = pitch;
    cmd.buttons = buttons;
    return cmd;
}

// The view from `eye` toward `point`.
inline p341::UserCmd viewAt(glm::vec3 eye, glm::vec3 point, std::uint16_t buttons = 0) {
    p341::UserCmd cmd = shots::fireAt(eye, point);
    cmd.buttons = buttons;
    return cmd;
}

// The uses of the last tick in their order, as "slot:skill" each.
inline std::string uses(const p341::World &world) {
    std::string text;
    for (const p341::GameEvent &event : shots::eventsOf(world, p341::EventType::SkillUse)) {
        text += (text.empty() ? "" : " ") + std::to_string(event.player) + ":" +
                std::to_string(event.param);
    }
    return text;
}

inline std::string useOf(const Skill &skill, int slot = kUser) {
    return std::to_string(slot) + ":" + std::to_string(skill.id());
}

// One tick in which `slot` presses the button of `skill`. The skill must be used.
inline void useSkill(p341::World &world, const Skill &skill, p341::UserCmd cmd = {},
                     int slot = kUser) {
    cmd.buttons = static_cast<std::uint16_t>(cmd.buttons | skill.button());
    players::advance(world, slot, cmd);
    REQUIRE(uses(world) == useOf(skill, slot));
}

// The same press, which must do nothing: compared with a world in which nobody presses it, only the
// stored buttons differ.
inline void checkNoUse(p341::World &world, const Skill &skill, p341::UserCmd cmd = {},
                       int slot = kUser) {
    p341::World idle = world;
    players::advance(idle, slot, cmd);
    cmd.buttons = static_cast<std::uint16_t>(cmd.buttons | skill.button());
    players::advance(world, slot, cmd);
    CHECK(uses(world) == "");
    CHECK(cooldownOf(world, skill, slot) == 0);
    CHECK(sameButButtons(world.state(), idle.state(), slot));
}

// The point `distance` away from `eye` along the view.
inline glm::vec3 along(glm::vec3 eye, float yaw, float pitch, float distance) {
    return eye + p341::viewForward(yaw, pitch) * distance;
}

// What the gravity of the config takes from the vertical velocity in one tick.
inline float gravityStep(const p341::World &world) {
    return world.config().move.gravity * p341::kTickSeconds;
}

inline float flatSpeed(const p341::World &world, int slot) {
    return glm::length(glm::vec2(players::playerOf(world, slot).velocity));
}

} // namespace skills
