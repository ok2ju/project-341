#pragma once

#include "bots/nav_graph.h"
#include "sim/limits.h"
#include "sim/world.h"

#include <array>
#include <cstdint>

namespace p341 {

inline constexpr int kFightTicks = 2 * kTickRate; // PLAN 9: 2 s [tune]

// True when the last tick started a round (ADR 9 rule 8): its events hold a MatchPhase event with
// `param` Freeze, or with `param` Playing when the config has no freeze. The first tick after
// `World::load` is a round start too.
bool isRoundStartTick(const World &world);

// What the bots of one team share (ADR 6.8). T20 holds the "in a fight" state of each slot of the
// team. T21 adds the round plan, the lanes, the claims and the escort.
class BotTeam {
  public:
    // `humanSlot` -1: no human in this team. T20 reads only `newTeam`.
    void reset(int newTeam, int difficulty, uint64_t seed, int humanSlot);

    // Reads the events of the last tick. Call it once per tick, before the bots of the team think.
    void update(const World &world, const NavGraph &graph);

    // True for a slot of this team in the kFightTicks calls of `update` from the one that read a
    // Damage event with this slot as the victim or the attacker (PLAN 9). A round start ends every
    // fight. It does not test `alive`. False for every slot before `reset`.
    bool inFight(int slot) const;

  private:
    std::array<int, kMaxTeamSize> fightTimers{}; // calls of `update` left, by slot % kMaxTeamSize
    int team = -1;                               // -1: no `reset` yet
};

} // namespace p341
