#pragma once

#include "bots/bot_team.h"
#include "bots/gunner.h"
#include "bots/nav_graph.h"
#include "bots/path_follower.h"
#include "bots/perception.h"
#include "bots/skill_use.h"
#include "core/pcg32.h"
#include "sim/user_cmd.h"
#include "sim/view.h"
#include "sim/world.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <optional>
#include <span>

namespace p341 {

inline constexpr int kDecisionTicks = 31;        // PLAN 9: four decisions per second
inline constexpr float kKeepGoalFactor = 1.15f;  // PLAN 9, times the score of the current goal
inline constexpr float kEscortDistance = 256.0f; // PLAN 9 [tune], units from the human
inline constexpr float kHelpSeconds = 4.0f;      // PLAN 9 [tune], the longest way to a teammate

// The scores of the goals, PLAN 9 [tune].
inline constexpr float kFightScoreBase = 0.6f;
inline constexpr float kFightScoreHealth = 0.4f; // times health / 100
inline constexpr float kZoneScoreLocked = 0.15f;
inline constexpr float kZoneScoreUnlocked = 0.5f;
inline constexpr float kZoneScoreContested = 0.9f; // the enemy counter runs
inline constexpr float kHelpScore = 0.55f;
inline constexpr float kLanePostScore = 0.5f; // also the score of Follow
inline constexpr float kChaseScore = 0.45f;
inline constexpr float kRetreatScore = 0.75f;
inline constexpr float kHoldScore = 0.1f;

inline constexpr int kRetreatHealth = 35; // PLAN 9 [tune]: a bot under it retreats

// The goals in the order of the table in PLAN 9. On equal scores the earlier one wins.
enum class GoalKind : uint8_t {
    Fight,    // a visible enemy
    Retreat,  // a hurt bot goes to a teammate that can protect it
    Zone,     // go to the zone
    Help,     // a teammate in a fight
    LanePost, // take the post of the lane, until the first contact or the zone unlock
    Follow,   // the human. Only the escort has it, in the place of LanePost
    Chase,    // a remembered enemy
    Hold,     // stay
};

// What a bot wants (ADR 6.8). Tests read it.
struct BotGoal {
    GoalKind kind;
    glm::vec3 target;
    int slot; // the enemy, the teammate or the human. Else -1
};

// One bot (ADR 6.8, ADR 9): perception, then the decision, then the aim, the skills and the
// command.
class Bot {
  public:
    // Forgets everything and seeds the generator of the bot from `seed` and `newSlot`. A slot
    // outside 0 to 9 has no player: such a bot holds no beliefs and does nothing.
    void reset(int newSlot, uint64_t seed);

    // Reads the state and the events of the last tick. Call it once per tick, before World::tick
    // and after the update of `team`, in rising slot order. `team` is the team of the bot.
    //
    // The bot decides in the call where (tick + slot) % kDecisionTicks is 0. The command moves the
    // player to its goal, out of the way of the human or as its fight needs. It turns the view and
    // holds fire, reload and zoom and requests a weapon by the rules of `Gunner`, and it presses
    // the skill buttons by the rules of `SkillUser`, at the difficulty of `team`. It never holds
    // walk or crouch.
    UserCmd think(const World &world, const NavGraph &graph, BotTeam &team);

    // The enemies that the bot saw or heard. Valid until the next `think` or `reset`. Empty before
    // `reset`.
    std::span<const Belief> beliefs() const { return perception.beliefs(); }

    // The goal of the last decision. `Hold` from `reset` and from each round start to the next
    // decision, and for a dead or inactive player.
    BotGoal goal() const { return currentGoal; }

    // The aim of the last `think`. It has no target for a dead or inactive player.
    const Gunner &gunner() const { return gunnerStage; }

    // Since the last `reset`, over all rounds.
    int stuckEvents() const { return stuckBefore + follower.stuckEvents(); }

  private:
    void startRound(int humanSlot);
    void decide(const World &world, const NavGraph &graph, BotTeam &team);
    SkillCommand useSkills(const World &world, const BotTeam &team, const DifficultyRow &difficulty,
                           std::optional<glm::vec3> newFight, bool isDecision);
    UserCmd move(const World &world, const NavGraph &graph, Footwork footwork);
    ViewAngles idleView(const World &world, const BotTeam &team, const UserCmd &movement) const;

    Perception perception;
    PathFollower follower;
    Gunner gunnerStage;
    SkillUser skillUser;
    Pcg32 rng;
    BotGoal currentGoal{.kind = GoalKind::Hold, .target = glm::vec3(0.0f), .slot = -1};
    glm::vec3 destination{0.0f}; // where a moving goal leads. The last decision set it
    int slot = -1;               // -1: no `reset` yet
    int stuckBefore = 0;         // the stuck events of the rounds before this one
    bool hasStarted = false;     // the follower knows its slot and the human
    bool isTravelling = false;   // in the last call, along a path of the follower
    bool hadContact = false;     // the first contact of this round has come (PLAN 9)
};

} // namespace p341
