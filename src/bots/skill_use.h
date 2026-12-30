#pragma once

#include "bots/gunner.h"
#include "bots/perception.h"
#include "core/pcg32.h"
#include "sim/limits.h"
#include "sim/skill.h"
#include "sim/view.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace p341 {

// How a bot uses its skills (PLAN 9 "Skill use"). The code reads the row of a skill and never asks
// which skill or which character it is.

inline constexpr int kSkillAimTicks = kTickRate; // [tune], 1 s: the longest wait for the aim

// True with the probability `chance`. Draws one number.
bool drawSkillUse(Pcg32 &rng, float chance);

// What a trigger knows beside the state of the own team and the zone.
struct SkillSituation {
    std::span<const Belief> beliefs;   // the enemies that the bot may act on
    std::optional<glm::vec3> newFight; // the target, in the decision that changed the goal to Fight
    // The waypoints still ahead. Empty: the bot does not travel or it knows an enemy.
    // NOLINTNEXTLINE(readability-redundant-member-init): without it, a caller must name the field
    std::span<const glm::vec3> path{};
    std::array<bool, kMaxTeamSize> matesInFight{}; // by slot % kMaxTeamSize, the human included
    // This skill waits for its aim. An `Escape` that turns the bot away from the enemy then counts
    // each belief, because the bot loses sight of the enemy. `SkillUser` sets it for each skill.
    bool isWaiting = false;
};

struct SkillAim {
    std::optional<glm::vec3> point; // empty: the skill needs no aim
};

// The aim of the skill `row` for the player of `slot`, or nothing when its trigger is false or its
// aim point is out of its range. For `Back` the range is the length of the way and has no part in
// this. An `AimPoint` skill also needs a way: its ray may stop at most
// `radius` before the floor under the aim point, or `kTetherArriveDistance` for a row with no
// radius. It does not check the cooldown.
std::optional<SkillAim> skillAim(const World &world, int slot, const SkillRow &row,
                                 const SkillSituation &situation);

// What the skills add to the command of the next tick.
struct SkillCommand {
    uint16_t buttons = 0;           // the skill buttons to press
    std::optional<ViewAngles> view; // the view that a skill waits for, or that it is pressed with
};

// The skill use of one bot. A decision draws for each ready skill whose trigger is true. A skill
// with an aim point then waits until the view of the bot arrives there.
class SkillUser {
  public:
    // No skill waits any more. `Bot` calls it at each round start and for a dead player.
    void reset() { waitCalls = {}; }

    // Call it once per tick for a living player. `isDecision` allows new draws. The bot turns to
    // the `view` of the result by at most the turn speed of `difficulty`. The buttons are pressed
    // in the call whose turn reaches that view.
    SkillCommand update(const World &world, int slot, const DifficultyRow &difficulty,
                        const SkillSituation &situation, bool isDecision, Pcg32 &rng);

  private:
    // How many more calls each skill may wait for its aim, by category. 0: it does not wait.
    std::array<int, kSkillsPerCharacter> waitCalls{};
};

} // namespace p341
