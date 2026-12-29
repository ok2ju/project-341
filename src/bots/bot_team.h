#pragma once

#include "bots/nav_graph.h"
#include "core/pcg32.h"
#include "map/map.h"
#include "sim/limits.h"
#include "sim/world.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace p341 {

inline constexpr int kFightTicks = 2 * kTickRate; // PLAN 9: 2 s [tune]
inline constexpr float kPostFraction = 0.7f;      // PLAN 9 [tune], of the path to the lane target
inline constexpr float kClaimSpacing = 64.0f;     // PLAN 9, units between two claimed nodes
inline constexpr int kLaneCount = 3;

// One row of the round plan (PLAN 9): the number of bots of lane 0, lane 1 and lane 2.
using LaneRow = std::array<uint8_t, kLaneCount>;

// The rows for a number of bots to place, in the order of the table in PLAN 9 [tune]. Empty outside
// 1 to 5.
std::span<const LaneRow> roundPlanRows(int botsToPlace);

// The target of the zone goal and of lane 1: the middle of the zone bounds in X and Y, at the
// bottom of the zone. Empty when the map has no zone.
std::optional<glm::vec3> zoneCentre(const MapData &map);

// True when the last tick started a round (ADR 9 rule 8): its events hold a MatchPhase event with
// `param` Freeze, or with `param` Playing when the config has no freeze. The first tick after
// `World::load` is a round start too.
bool isRoundStartTick(const World &world);

// What the bots of one team share (ADR 6.8): the "in a fight" state of each slot, the round plan
// with its lanes and posts, the escort and the claimed navigation nodes.
class BotTeam {
  public:
    // Seeds the generator of the team from `seed` and `newTeam`. A `newHumanSlot` that is not a
    // slot of this team, such as -1, means no human. The bots of the team read `newDifficulty`.
    void reset(int newTeam, int newDifficulty, uint64_t seed, int newHumanSlot);

    int difficulty() const { return teamDifficulty; } // of `reset`

    // Reads the events of the last tick. Call it once per tick, before the bots of the team think.
    // On a round start it ends every fight and every claim and draws the round plan (PLAN 9).
    // Between two round starts the lanes, the posts and the escort do not change.
    void update(const World &world, const NavGraph &graph);

    // True for a slot of this team in the kFightTicks calls of `update` from the one that read a
    // Damage event with this slot as the victim or the attacker (PLAN 9). A round start ends every
    // fight. It does not test `alive`. False for every slot before `reset`.
    bool inFight(int slot) const;

    // 0 to 2. -1: the escort, the human, an inactive slot or not a slot of this team.
    int lane(int slot) const;

    // The point at kPostFraction of the shortest path from the spawn index 0 of the team to the
    // target of the lane of `slot`. Empty: no lane, no target in the map or no path.
    std::optional<glm::vec3> post(int slot) const;

    // The target of the lane of `slot` in `map` (PLAN 7). Empty: no lane, or no target in the map.
    std::optional<glm::vec3> laneTarget(const MapData &map, int slot) const;

    // The lowest active slot of the team that is not the human. -1: no such slot, or no human.
    int escortSlot() const { return escort; }

    int humanSlot() const { return human; } // -1: no human in this team

    // The index of the node that `slot` claims, or -1.
    int claim(int slot) const;

    // Releases the claim of `slot`, then claims the free node nearest to `target` and returns it.
    // A free node is at least kClaimSpacing from the claim of every other slot, and `times` (of
    // `navTravelTimes`) reaches it. An empty `times` tests no time. -1: no free node, or not a slot
    // of this team. Use the graph of `update`.
    int claimNear(int slot, glm::vec3 target, const NavGraph &graph, std::span<const float> times);

    void release(int slot); // claim(slot) becomes -1

  private:
    bool hasSlot(int slot) const { return slot >= 0 && slot < kMaxPlayers && teamOf(slot) == team; }
    void drawPlan(const World &world, const NavGraph &graph);

    // Each list by slot has the index slot % kMaxTeamSize.
    std::array<int, kMaxTeamSize> fightTimers{}; // calls of `update` left
    std::array<int, kMaxTeamSize> lanes{};       // valid after `reset`
    std::array<int, kMaxTeamSize> claims{};      // valid after `reset`
    std::array<std::optional<glm::vec3>, kLaneCount> posts;
    Pcg32 rng;
    int team = -1; // -1: no `reset` yet
    int teamDifficulty = 0;
    int human = -1;
    int escort = -1;
};

} // namespace p341
